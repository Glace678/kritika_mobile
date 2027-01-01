#include "core/gfx/egl_render_device.hpp"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <dlfcn.h>
#include <limits>
#include <stdexcept>
#include <string>
#include <type_traits>

namespace kritika::gfx {
namespace {
using P=void*; using I=int; using U=unsigned; using B=unsigned char;
using C=const char*; using Z=std::intptr_t;
using FProc=void(*)();
struct Lib {
    P h;
    explicit Lib(C path):h(dlopen(path,RTLD_LOCAL|RTLD_NOW)) {
        if(!h)throw std::runtime_error(dlerror());
    }
    ~Lib(){dlclose(h);}
    template<class F> F symbol(C n,bool required=true) const {
        P v=dlsym(h,n);
        if(!v&&required)throw std::runtime_error(std::string("missing symbol ")+n);
        return reinterpret_cast<F>(v);
    }
};
constexpr I none=0x3038;
constexpr U surfaceless=0x31dd;
constexpr U array_buffer=0x8892;
constexpr U float_type=0x1406;
constexpr U color_bit=0x4000;
constexpr U rgba=0x1908;
constexpr U unsigned_byte=0x1401;
bool valid(Color c) noexcept{
    for(float v:{c.r,c.g,c.b,c.a})if(!std::isfinite(v)||v<0||v>1)return false;
    return true;
}
// The host runtime uses inline original GLSL so the diagnostic is independent
// of cwd and APK asset packaging. GLES3 GLSL files are also in shaders_mobile/.
constexpr C vertex300="#version 300 es\nlayout(location=0) in vec2 position; layout(location=1) in vec4 color; out vec4 v_color; void main(){ gl_Position=vec4(position,0.0,1.0); gl_PointSize=3.0; v_color=color; }";
constexpr C fragment300="#version 300 es\nprecision mediump float; in vec4 v_color; out vec4 output_color; void main(){ output_color=v_color; }";
constexpr C vertex100="attribute vec2 position; attribute vec4 color; varying vec4 v_color; void main(){ gl_Position=vec4(position,0.0,1.0); gl_PointSize=3.0; v_color=color; }";
constexpr C fragment100="precision mediump float; varying vec4 v_color; void main(){ gl_FragColor=v_color; }";
} // namespace

struct EglRenderDevice::Impl {
    Lib egl{"libEGL.so.1"},gles{"libGLESv2.so.2"};
#define E(ret,n,...) ret(*n)(__VA_ARGS__)=egl.symbol<decltype(n)>(#n)
#define G(ret,n,...) ret(*n)(__VA_ARGS__)=gles.symbol<decltype(n)>(#n)
    P(*eglGetPlatformDisplay)(U,P,const Z*)=egl.symbol<decltype(eglGetPlatformDisplay)>("eglGetPlatformDisplay",false);
    E(FProc,eglGetProcAddress,C);
    E(U,eglInitialize,P,I*,I*); E(U,eglBindAPI,U);
    E(U,eglChooseConfig,P,const I*,P*,I,I*);
    E(P,eglCreatePbufferSurface,P,P,const I*);
    E(P,eglCreateContext,P,P,P,const I*);
    E(U,eglMakeCurrent,P,P,P,P);
    E(U,eglDestroySurface,P,P); E(U,eglDestroyContext,P,P); E(U,eglTerminate,P);
    E(C,eglQueryString,P,I); E(I,eglGetError);
    G(const B*,glGetString,U); G(U,glGetError);
    G(void,glViewport,I,I,I,I); G(void,glClearColor,float,float,float,float); G(void,glClear,U);
    G(U,glCreateShader,U); G(void,glShaderSource,U,I,const C*,const I*);
    G(void,glCompileShader,U); G(void,glGetShaderiv,U,U,I*);
    G(void,glGetShaderInfoLog,U,I,I*,char*); G(void,glDeleteShader,U);
    G(U,glCreateProgram); G(void,glAttachShader,U,U); G(void,glBindAttribLocation,U,U,C);
    G(void,glLinkProgram,U); G(void,glGetProgramiv,U,U,I*);
    G(void,glGetProgramInfoLog,U,I,I*,char*); G(void,glUseProgram,U); G(void,glDeleteProgram,U);
    G(void,glGenBuffers,I,U*); G(void,glBindBuffer,U,U); G(void,glBufferData,U,Z,const void*,U);
    G(void,glBufferSubData,U,Z,Z,const void*); G(void,glDeleteBuffers,I,const U*);
    G(void,glEnableVertexAttribArray,U); G(void,glVertexAttribPointer,U,I,U,B,I,const void*);
    G(void,glDrawArrays,U,I,I); G(void,glReadPixels,I,I,I,I,U,U,P);
    G(void,glPixelStorei,U,I); G(void,glFinish);
    void(*glGenVertexArrays)(I,U*)=gles.symbol<decltype(glGenVertexArrays)>("glGenVertexArrays",false);
    void(*glBindVertexArray)(U)=gles.symbol<decltype(glBindVertexArray)>("glBindVertexArray",false);
    void(*glDeleteVertexArrays)(I,const U*)=gles.symbol<decltype(glDeleteVertexArrays)>("glDeleteVertexArrays",false);
#undef E
#undef G
    P display{},surface{},context{};
    bool initialized{};
    U program{},buffer{},vao{};
    int version{};
    std::string egl_vendor,gl_vendor,renderer,gl_version;
    ~Impl(){
        if(!initialized)return;
        if(context&&surface&&eglMakeCurrent(display,surface,surface,context)){
            if(vao&&glDeleteVertexArrays)glDeleteVertexArrays(1,&vao);
            if(buffer)glDeleteBuffers(1,&buffer);
            if(program)glDeleteProgram(program);
        }
        eglMakeCurrent(display,nullptr,nullptr,nullptr);
        if(context)eglDestroyContext(display,context);
        if(surface)eglDestroySurface(display,surface);
        eglTerminate(display);
    }
    void require(bool b,C message){
        if(!b)throw std::runtime_error(std::string(message)+" EGL error "+std::to_string(eglGetError()));
    }
    void require_gl(C op){
        const U error=glGetError();
        if(error)throw std::runtime_error(std::string(op)+" GL error "+std::to_string(error));
    }
    U shader(U stage,C source){
        U id=glCreateShader(stage);
        if(!id)throw std::runtime_error("glCreateShader failed");
        glShaderSource(id,1,&source,nullptr);glCompileShader(id);I ok=0;glGetShaderiv(id,0x8b81,&ok);
        if(!ok){
            std::array<char,1024> log{};glGetShaderInfoLog(id,static_cast<I>(log.size()),nullptr,log.data());
            glDeleteShader(id);throw std::runtime_error(std::string("shader compile: ")+log.data());
        }
        return id;
    }
    void setup(Extent2D extent){
        if(eglGetPlatformDisplay)display=eglGetPlatformDisplay(surfaceless,nullptr,nullptr);
        if(!display){
            using Ext=P(*)(U,P,const I*);
            auto ext=reinterpret_cast<Ext>(eglGetProcAddress("eglGetPlatformDisplayEXT"));
            if(ext)display=ext(surfaceless,nullptr,nullptr);
        }
        require(display!=nullptr,"surfaceless display");
        I maj=0,min=0;require(eglInitialize(display,&maj,&min)!=0,"eglInitialize");
        initialized=true;require(eglBindAPI(0x30a0)!=0,"eglBindAPI");
        for(int v:{3,2}){
            I attrs[]={0x3033,1,0x3040,v==3?0x40:4,0x3024,8,0x3023,8,0x3022,8,0x3021,8,none};
            P config{};I n=0;if(!eglChooseConfig(display,attrs,&config,1,&n)||!n)continue;
            I p[]{0x3057,static_cast<I>(extent.width),0x3056,static_cast<I>(extent.height),none};
            I c[]{0x3098,v,none};
            surface=eglCreatePbufferSurface(display,config,p);if(!surface)continue;
            context=eglCreateContext(display,config,nullptr,c);
            if(context&&eglMakeCurrent(display,surface,surface,context)){version=v;break;}
            if(context)eglDestroyContext(display,context);
            eglDestroySurface(display,surface);context=nullptr;surface=nullptr;
        }
        require(version!=0,"context/pbuffer");
        auto text=[](C s){if(!s)throw std::runtime_error("missing runtime string");return std::string(s);};
        egl_vendor=text(eglQueryString(display,0x3053));
        gl_vendor=text(reinterpret_cast<C>(glGetString(0x1f00)));
        renderer=text(reinterpret_cast<C>(glGetString(0x1f01)));
        gl_version=text(reinterpret_cast<C>(glGetString(0x1f02)));
        U vs=shader(0x8b31,version==3?vertex300:vertex100);
        U fs=shader(0x8b30,version==3?fragment300:fragment100);
        program=glCreateProgram();
        if(!program)throw std::runtime_error("glCreateProgram failed");
        glAttachShader(program,vs);glAttachShader(program,fs);
        glBindAttribLocation(program,0,"position");glBindAttribLocation(program,1,"color");glLinkProgram(program);
        glDeleteShader(vs);glDeleteShader(fs);
        I linked=0;glGetProgramiv(program,0x8b82,&linked);
        if(!linked){
            std::array<char,1024> log{};glGetProgramInfoLog(program,static_cast<I>(log.size()),nullptr,log.data());
            throw std::runtime_error(std::string("program link: ")+log.data());
        }
        if(version==3&&glGenVertexArrays&&glBindVertexArray&&glDeleteVertexArrays){
            glGenVertexArrays(1,&vao);glBindVertexArray(vao);
        }
        glGenBuffers(1,&buffer);glBindBuffer(array_buffer,buffer);
        glBufferData(array_buffer,static_cast<Z>(max_vertices*sizeof(Vertex)),nullptr,0x88e8); // dynamic draw
        require_gl("VBO allocation");require(buffer!=0,"VBO name");
        require(eglMakeCurrent(display,nullptr,nullptr,nullptr)!=0,"release initial context");
    }
};
EglRenderDevice::EglRenderDevice() noexcept=default;
EglRenderDevice::~EglRenderDevice()=default;
void EglRenderDevice::fail(C reason) noexcept {
    std::snprintf(error_.data(),error_.size(),"%s",reason);state_=RenderDeviceState::lost;active_={};
}
std::string_view EglRenderDevice::last_error() const noexcept{return error_.data();}
Status EglRenderDevice::initialize(Extent2D e) noexcept {
    if(state_!=RenderDeviceState::unavailable)return {Error::invalid_state};
    if(!e.valid()||e.width>8192||e.height>8192)return {Error::invalid_argument};
    try{
        auto impl=std::make_unique<Impl>();impl->setup(e);impl_=std::move(impl);
        extent_=e;state_=RenderDeviceState::idle;error_={};return {};
    }catch(const std::exception& ex){std::snprintf(error_.data(),error_.size(),"%s",ex.what());return {Error::unavailable};}
}
void EglRenderDevice::shutdown() noexcept {
    impl_.reset();state_=RenderDeviceState::unavailable;active_={};extent_={};
}
GlesCapabilities EglRenderDevice::capabilities() const noexcept {
    if(!impl_)return {};
    return {impl_->version,impl_->egl_vendor,impl_->gl_vendor,impl_->renderer,impl_->gl_version};
}
bool EglRenderDevice::valid_token(FrameToken t) const noexcept {
    return state_==RenderDeviceState::recording&&static_cast<bool>(t)&&t.value==active_.value;
}
Result<FrameToken> EglRenderDevice::begin_frame(Extent2D e) noexcept {
    if(state_!=RenderDeviceState::idle)return {{},Error::invalid_state};
    if(e.width!=extent_.width||e.height!=extent_.height)return {{},Error::invalid_argument};
    if(serial_==std::numeric_limits<u64>::max()){fail("frame token exhausted");return {{},Error::invalid_state};}
    auto& g=*impl_;
    if(!g.eglMakeCurrent(g.display,g.surface,g.surface,g.context)){fail("eglMakeCurrent failed");return {{},Error::unavailable};}
    g.glViewport(0,0,static_cast<I>(e.width),static_cast<I>(e.height));
    active_={++serial_};state_=RenderDeviceState::recording;
    if(auto s=gpu_status("viewport");!s)return {{},s.error};
    return {active_,Error::ok};
}
Status EglRenderDevice::gpu_status(C op) noexcept {
    U e=impl_->glGetError();
    if(e){
        char msg[96];std::snprintf(msg,sizeof(msg),"%s: GLES error 0x%x",op,e);
        fail(msg);return {Error::unavailable};
    }
    return {};
}
Status EglRenderDevice::clear(FrameToken t,Color c) noexcept {
    if(!valid_token(t))return {Error::invalid_handle};
    if(!valid(c))return {Error::invalid_argument};
    impl_->glClearColor(c.r,c.g,c.b,c.a);impl_->glClear(color_bit);return gpu_status("clear");
}
Status EglRenderDevice::draw(FrameToken t,Primitive p,std::span<const Vertex> v) noexcept {
    if(!valid_token(t))return {Error::invalid_handle};
    if(v.empty()||v.size()>max_vertices)return {v.empty()?Error::invalid_argument:Error::insufficient_capacity};
    if((p!=Primitive::triangles&&p!=Primitive::points)||(p==Primitive::triangles&&v.size()%3))
        return {Error::invalid_argument};
    for(const auto& x:v)if(!std::isfinite(x.position.x)||!std::isfinite(x.position.y)||!valid(x.color))
        return {Error::invalid_argument};
    auto& g=*impl_;
    if(g.vao)g.glBindVertexArray(g.vao);
    g.glUseProgram(g.program);g.glBindBuffer(array_buffer,g.buffer);
    g.glBufferSubData(array_buffer,0,static_cast<Z>(v.size_bytes()),v.data());
    g.glEnableVertexAttribArray(0);g.glEnableVertexAttribArray(1);
    g.glVertexAttribPointer(0,2,float_type,0,static_cast<I>(sizeof(Vertex)),nullptr);
    g.glVertexAttribPointer(1,4,float_type,0,static_cast<I>(sizeof(Vertex)),reinterpret_cast<const void*>(offsetof(Vertex,color)));
    g.glDrawArrays(p==Primitive::triangles?0x0004:0x0000,0,static_cast<I>(v.size()));
    return gpu_status("draw");
}
Status EglRenderDevice::read_rgba(FrameToken t,std::span<u8> output) noexcept {
    if(!valid_token(t))return {Error::invalid_handle};
    std::size_t count=0,bytes=0;
    if(!checked_multiply(extent_.width,extent_.height,count)||!checked_multiply(count,4,bytes))
        return {Error::invalid_argument};
    if(output.size()<bytes)return {Error::insufficient_capacity};
    auto& g=*impl_;
    g.glPixelStorei(0x0d05,1);
    g.glReadPixels(0,0,static_cast<I>(extent_.width),static_cast<I>(extent_.height),rgba,unsigned_byte,output.data());
    g.glFinish();return gpu_status("readback");
}
Status EglRenderDevice::end_frame(FrameToken t) noexcept {
    if(!valid_token(t))return {Error::invalid_handle};
    impl_->glFinish();if(auto s=gpu_status("finish");!s)return s;
    if(!impl_->eglMakeCurrent(impl_->display,nullptr,nullptr,nullptr)){fail("release context failed");return {Error::unavailable};}
    active_={};state_=RenderDeviceState::idle;return {};
}
void EglRenderDevice::cancel_frame(FrameToken t) noexcept {
    if(!valid_token(t))return;
    if(!impl_->eglMakeCurrent(impl_->display,nullptr,nullptr,nullptr)){fail("cancel release context failed");return;}
    active_={};state_=RenderDeviceState::idle;
}
static_assert(std::is_standard_layout_v<Vertex>);
static_assert(offsetof(Vertex,color)==2*sizeof(float));
} // namespace kritika::gfx
