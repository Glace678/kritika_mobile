#include "core/gfx/egl_render_device.hpp"
#include "core/gfx/skinning.hpp"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <dlfcn.h>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
using namespace kritika;
using namespace kritika::gfx;
namespace {
using P=void*;using I=int;using U=unsigned;using Z=std::intptr_t;using C=const char*;using B=unsigned char;
template<class F> F sym(P h,C name){P x=dlsym(h,name);if(!x)throw std::runtime_error(std::string("missing ")+name);return reinterpret_cast<F>(x);}
struct Lib{P h=dlopen("libGLESv2.so.2",RTLD_NOW|RTLD_LOCAL);~Lib(){if(h)dlclose(h);}};
void check(bool b,C message){if(!b)throw std::runtime_error(message);}
struct alignas(16) Input {std::array<float,4> p; std::array<u32,4> idx; std::array<float,4> w;};
static_assert(sizeof(Input)==48);
}
int main(int argc,char** argv){
    if(argc!=2)return 2;
    try{
        std::ifstream src(argv[1]);check(bool(src),"compute shader source unavailable");
        std::string source((std::istreambuf_iterator<char>(src)),{});
        EglRenderDevice d;check(bool(d.initialize({16,16})),"EGL initialization failed");
        const auto c=d.capabilities();
        check(c.context_version>=3,"GLES3 context unavailable; compute parity not run");
        auto token=d.begin_frame({16,16});check(bool(token),"begin frame failed");
        Lib lib;check(lib.h!=nullptr,"libGLESv2.so.2 unavailable");
#define G(ret,name,...) auto name=sym<ret(*)(__VA_ARGS__)>(lib.h,#name)
        G(U,glGetError);G(void,glGetIntegerv,U,I*);
        G(U,glCreateShader,U);G(void,glShaderSource,U,I,const C*,const I*);
        G(void,glCompileShader,U);G(void,glGetShaderiv,U,U,I*);
        G(void,glGetShaderInfoLog,U,I,I*,char*);G(void,glDeleteShader,U);
        G(U,glCreateProgram);G(void,glAttachShader,U,U);G(void,glLinkProgram,U);G(void,glGetProgramiv,U,U,I*);
        G(void,glGetProgramInfoLog,U,I,I*,char*);G(void,glDeleteProgram,U);G(void,glUseProgram,U);
        G(void,glGenBuffers,I,U*);G(void,glBindBuffer,U,U);G(void,glBufferData,U,Z,const void*,U);
        G(void,glBindBufferBase,U,U,U);G(void,glDispatchCompute,U,U,U);G(void,glMemoryBarrier,U);
        G(P,glMapBufferRange,U,Z,Z,U);G(B,glUnmapBuffer,U);G(void,glDeleteBuffers,I,const U*);
#undef G
        I bindings=0;glGetIntegerv(0x90dd,&bindings);check(glGetError()==0&&bindings>=3,"insufficient SSBO bindings");
        U shader=glCreateShader(0x91b9);check(shader!=0,"glCreateShader compute failed");
        const auto ptr=source.c_str();glShaderSource(shader,1,&ptr,nullptr);glCompileShader(shader);
        I ok=0;glGetShaderiv(shader,0x8b81,&ok);
        if(!ok){std::array<char,2048> msg{};glGetShaderInfoLog(shader,static_cast<I>(msg.size()),nullptr,msg.data());throw std::runtime_error(msg.data());}
        U program=glCreateProgram();check(program!=0,"program creation failed");
        glAttachShader(program,shader);glLinkProgram(program);glDeleteShader(shader);glGetProgramiv(program,0x8b82,&ok);
        if(!ok){std::array<char,2048> msg{};glGetProgramInfoLog(program,static_cast<I>(msg.size()),nullptr,msg.data());throw std::runtime_error(msg.data());}
        std::array<Mat4x3,max_bones> matrices{};
        std::array<Input,max_bones> vertices{};
        for(std::size_t k=0;k<max_bones;++k){
            const float a=static_cast<float>(k)*.009f,co=std::cos(a),si=std::sin(a);
            matrices[k].row={co,-si,0,a,si,co,0,-a*.5f,0,0,1+a*.1f,a*.2f};
            vertices[k]={{.11f*a,-.2f,.3f,1.f},
                {static_cast<u32>(k),static_cast<u32>((k+127)%max_bones),
                 static_cast<u32>((k+255)%max_bones),static_cast<u32>((k+383)%max_bones)},
                {.125f,.375f,.25f,.25f}};
        }
        SkinningPalette cpu;check(bool(cpu.assign(matrices)),"CPU palette setup failed");
        std::array<std::array<float,4>,max_bones> results{};
        std::array<U,3> buffers{};glGenBuffers(static_cast<I>(buffers.size()),buffers.data());
        constexpr U ssbo=0x90d2;
        glBindBuffer(ssbo,buffers[0]);glBufferData(ssbo,static_cast<Z>(sizeof(matrices)),matrices.data(),0x88e4);glBindBufferBase(ssbo,0,buffers[0]);
        glBindBuffer(ssbo,buffers[1]);glBufferData(ssbo,static_cast<Z>(sizeof(vertices)),vertices.data(),0x88e4);glBindBufferBase(ssbo,1,buffers[1]);
        glBindBuffer(ssbo,buffers[2]);glBufferData(ssbo,static_cast<Z>(sizeof(results)),nullptr,0x88e9);glBindBufferBase(ssbo,2,buffers[2]);
        glUseProgram(program);glDispatchCompute(static_cast<U>(max_bones/64),1,1);glMemoryBarrier(0x2000|0x0200);
        check(glGetError()==0,"compute dispatch failed");
        glBindBuffer(ssbo,buffers[2]);
        P mapped=glMapBufferRange(ssbo,0,static_cast<Z>(sizeof(results)),1);check(mapped!=nullptr,"compute result map failed");
        std::memcpy(results.data(),mapped,sizeof(results));check(glUnmapBuffer(ssbo)!=0,"unmap failed");
        float maximum=0;
        for(std::size_t k=0;k<max_bones;++k){
            SkinWeights weights{};weights.weight=vertices[k].w;
            for(std::size_t i=0;i<4;++i)weights.bone[i]=static_cast<u16>(vertices[k].idx[i]);
            const auto actual=cpu.skin_point({vertices[k].p[0],vertices[k].p[1],vertices[k].p[2]},weights);
            check(bool(actual),"CPU reference failure");
            const std::array<float,4> expect{actual.value.x,actual.value.y,actual.value.z,1};
            for(std::size_t i=0;i<4;++i){
                const float error=std::abs(results[k][i]-expect[i]);
                check(std::isfinite(error)&&error<.0001f,"compute/CPU parity mismatch");
                maximum=std::max(maximum,error);
            }
        }
        glDeleteBuffers(static_cast<I>(buffers.size()),buffers.data());glDeleteProgram(program);
        check(glGetError()==0,"compute cleanup error");check(bool(d.end_frame(token.value)),"end frame failed");
        std::cout<<"renderer="<<c.renderer<<"\nversion="<<c.version<<"\nssbo_bindings="<<bindings
                 <<"\nbones=512\nvertices=512\ncomponents_compared=2048\nmax_abs_error="<<maximum<<"\nPASS\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
