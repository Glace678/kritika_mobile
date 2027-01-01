#include <array>
#include <cmath>
#include <cstdint>
#include <dlfcn.h>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
using P=void*; using I=int; using U=unsigned; using B=unsigned char; using C=const char*;
using Z=std::intptr_t;
template<class F> F sym(P h,C n){auto p=dlsym(h,n);if(!p)throw std::runtime_error(std::string("missing ")+n);return reinterpret_cast<F>(p);}
#define EGL(ret,name,...) auto name=sym<ret(*)(__VA_ARGS__)>(egl,#name)
#define GL(ret,name,...) auto name=sym<ret(*)(__VA_ARGS__)>(gles,#name)
struct Lib { P h; explicit Lib(C n):h(dlopen(n,RTLD_NOW|RTLD_LOCAL)){if(!h)throw std::runtime_error(dlerror());} ~Lib(){dlclose(h);} };
void run(C path){
 Lib e("libEGL.so.1"),g("libGLESv2.so.2");P egl=e.h,gles=g.h;
 EGL(P,eglGetPlatformDisplay,U,P,const Z*);
 EGL(U,eglInitialize,P,I*,I*); EGL(U,eglBindAPI,U);
 EGL(U,eglChooseConfig,P,const I*,P*,I,I*);
 EGL(P,eglCreatePbufferSurface,P,P,const I*);
 EGL(P,eglCreateContext,P,P,P,const I*); EGL(U,eglMakeCurrent,P,P,P,P);
 EGL(U,eglDestroySurface,P,P); EGL(U,eglDestroyContext,P,P); EGL(U,eglTerminate,P);
 EGL(C,eglQueryString,P,I); EGL(I,eglGetError);
 auto check=[&](bool b,C x){if(!b)throw std::runtime_error(std::string(x)+" EGL error "+std::to_string(eglGetError()));};
 constexpr I NONE=0x3038; P d=eglGetPlatformDisplay(0x31dd,nullptr,nullptr);check(d,"surfaced display");
 I major=0,minor=0;check(eglInitialize(d,&major,&minor),"eglInitialize");check(eglBindAPI(0x30a0),"eglBindAPI");
 P context=nullptr,surface=nullptr;I version=0;
 for(I v:{3,2}){
  I cfgattrs[]={0x3033,1,0x3040,v==3?0x40:4,0x3024,8,0x3023,8,0x3022,8,0x3021,8,NONE};
  P cfg=nullptr;I count=0;if(!eglChooseConfig(d,cfgattrs,&cfg,1,&count)||!count)continue;
  I surfattrs[]={0x3057,64,0x3056,64,NONE}, ctxattrs[]={0x3098,v,NONE};
  surface=eglCreatePbufferSurface(d,cfg,surfattrs);if(!surface)continue;
  context=eglCreateContext(d,cfg,nullptr,ctxattrs);
  if(context&&eglMakeCurrent(d,surface,surface,context)){version=v;break;}
  if(context)eglDestroyContext(d,context);
  eglDestroySurface(d,surface);context=nullptr;surface=nullptr;
 }
 check(version!=0,"GLES context");
 GL(const B*,glGetString,U);GL(U,glGetError);
 GL(void,glViewport,I,I,I,I);GL(void,glClearColor,float,float,float,float);
 GL(void,glClear,U); GL(void,glScissor,I,I,I,I); GL(void,glEnable,U); GL(void,glDisable,U);
 GL(void,glFinish);GL(void,glReadPixels,I,I,I,I,U,U,P);
 // Genuine GLES raster-target operations: clear the pbuffer and render a distinct
 // scissored rectangle. Read back every pixel through GLES, not an image generator.
 glViewport(0,0,64,64); glClearColor(.12f,.20f,.36f,1.0f);glClear(0x4000);
 glEnable(0x0c11);glScissor(16,16,32,32);
 glClearColor(.20f,.85f,.45f,1.0f);glClear(0x4000);glDisable(0x0c11);glFinish();
 if(glGetError())throw std::runtime_error("GLES render error");
 std::array<B,64*64*4> pixels{};glReadPixels(0,0,64,64,0x1908,0x1401,pixels.data());glFinish();
 if(glGetError())throw std::runtime_error("GLES readback error");
 int wrong=0,fg=0;
 for(int y=0;y<64;++y)for(int x=0;x<64;++x){
  bool inside=x>=16&&x<48&&y>=16&&y<48;fg+=inside;
  const std::array<int,4> expect=inside?std::array<int,4>{51,217,115,255}:std::array<int,4>{31,51,92,255};
  for(int c=0;c<4;++c)if(std::abs(int(pixels[4*(64*y+x)+c])-expect[c])>2)++wrong;
 }
 if(wrong)throw std::runtime_error("pixel mismatches "+std::to_string(wrong));
 std::ofstream out(path,std::ios::binary);
 for(int y=63;y>=0;--y)out.write(reinterpret_cast<C>(&pixels[4*64*y]),64*4);
 out.close();if(!out)throw std::runtime_error("raw write failed");
 std::cout<<"platform=EGL_PLATFORM_SURFACELESS_MESA\negl_api="<<major<<'.'<<minor<<"\ncontext=GLES"<<version
  <<"\negl_vendor="<<eglQueryString(d,0x3053)<<"\negl_version="<<eglQueryString(d,0x3054)
  <<"\ngl_vendor="<<reinterpret_cast<C>(glGetString(0x1f00))<<"\ngl_renderer="<<reinterpret_cast<C>(glGetString(0x1f01))
  <<"\ngl_version="<<reinterpret_cast<C>(glGetString(0x1f02))<<"\nchecked_pixels=4096\nforeground_pixels="<<fg<<"\nchannel_mismatches="<<wrong<<"\nresult=PASS\n";
 check(eglMakeCurrent(d,nullptr,nullptr,nullptr),"release context");check(eglDestroyContext(d,context),"destroy context");check(eglDestroySurface(d,surface),"destroy surface");check(eglTerminate(d),"terminate");
}
int main(int argc,char**argv){if(argc!=2)return 2;try{run(argv[1]);}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}return 0;}
