#include "core/gfx/egl_render_device.hpp"
#include "core/vfx/particle_pool.hpp"
#include <array>
#include <algorithm>
#include <cstdlib>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <numbers>
#include <span>
using namespace kritika;
using namespace kritika::gfx;
using namespace kritika::vfx;
namespace {
constexpr unsigned width=320,height=180,frames=600;
constexpr float aspect=static_cast<float>(height)/static_cast<float>(width);
constexpr float tau=2*std::numbers::pi_v<float>;
constexpr Color bg{.022f,.035f,.075f,1};
Vec2 orbit(float angle,float r) {return {std::cos(angle)*r*aspect,std::sin(angle)*r};}
Color unpack(u32 rgba,float fade){
    const auto f=[&](unsigned shift){return static_cast<float>((rgba>>shift)&255)/255*fade;};
    return {f(24),f(16),f(8),1};
}
using Mesh=std::array<Vertex,1024>;
void tri(Mesh& m,std::size_t& n,Vec2 a,Vec2 b,Vec2 c,Color color){
    if(n+3>m.size())std::abort();
    m[n++]={a,color};m[n++]={b,color};m[n++]={c,color};
}
void quad(Mesh& m,std::size_t& n,float x0,float x1,float y0,float y1,Color c){
    tri(m,n,{x0,y0},{x1,y0},{x1,y1},c);tri(m,n,{x0,y0},{x1,y1},{x0,y1},c);
}
void ring(Mesh& m,std::size_t& n,float angle,float outer,float inner,Color color){
    constexpr int sides=32;
    for(int k=0;k<sides;++k){
        const float a=angle+tau*static_cast<float>(k)/sides,b=angle+tau*static_cast<float>(k+1)/sides;
        const auto o0=orbit(a,outer),o1=orbit(b,outer),i0=orbit(a,inner),i1=orbit(b,inner);
        tri(m,n,o0,o1,i1,color);tri(m,n,o0,i1,i0,color);
    }
}
u64 hash_rgba(std::span<const u8> b){
    u64 h=1469598103934665603ULL;
    for(u8 x:b){h^=x;h*=1099511628211ULL;}
    return h;
}
Color mix(float k,Color a,Color b){return {a.r+(b.r-a.r)*k,a.g+(b.g-a.g)*k,a.b+(b.b-a.b)*k,1};}
}
int main(int argc,char** argv){
    if(argc!=2){std::cerr<<"usage: procedural_visual <readback.rgba>\n";return 2;}
    EglRenderDevice dev;
    if(!dev.initialize({width,height})){std::cerr<<dev.last_error()<<'\n';return 1;}
    const auto caps=dev.capabilities();
    std::cout<<"egl_vendor="<<caps.egl_vendor<<"\ngl_vendor="<<caps.gl_vendor<<"\nrenderer="<<caps.renderer
             <<"\nversion="<<caps.version<<"\ncontext=GLES"<<caps.context_version<<'\n';
    std::ofstream out(argv[1],std::ios::binary);
    if(!out)return 1;
    ParticlePool pool;
    constexpr unsigned spokes=16;
    constexpr std::array<u32,4> colors{0x45dcecffU,0x719affffU,0xffc45fffU,0xff789affU};
    std::array<EmitterHandle,spokes> handles{};
    for(unsigned k=0;k<spokes;++k) {
        const float a=tau*static_cast<float>(k)/spokes;
        auto e=pool.create_emitter({{std::cos(a)*.37f*aspect,std::sin(a)*.37f,0},1.65f,colors[k%colors.size()]});
        if(!e)return 1;
        handles[k]=e.value;
    }
    std::array<ParticleSnapshot,ParticlePool::capacity> particles{};
    std::array<Vertex,ParticlePool::capacity> points{};
    std::array<u8,width*height*4> rgba{};
    Mesh mesh{};
    u64 first_hash=0,last_hash=0,prior_hash=0;
    unsigned changed_frames=0,non_background_min=width*height;
    std::size_t peak=0;
    for(unsigned frame=0;frame<frames;++frame){
        const float time=static_cast<float>(frame)/60.f;
        if(!pool.advance(1.f/60.f))return 1;
        for(unsigned k=0;k<spokes;++k){
            float a=tau*static_cast<float>(k)/spokes;
            const Vec2 origin=orbit(a,.36f+.045f*std::sin(time*3+a*4));
            // The point field is deterministic but pulses in emission density.
            const u32 count=2U+static_cast<u32>((frame+k)%3U==0);
            const auto r=pool.spawn({handles[k],{origin.x,origin.y,0},count,1});
            if(!r&&r.error!=Error::insufficient_capacity)return 1;
        }
        peak=std::max(peak,pool.live_count());
        auto snap=pool.snapshot(particles);if(!snap)return 1;
        for(std::size_t i=0;i<snap.value;++i){
            const auto& p=particles[i];
            const float fade=.25f+.75f*std::clamp(p.remaining_seconds/1.65f,0.f,1.f);
            points[i]={{p.position.x,p.position.y},unpack(p.rgba,fade)};
        }
        std::size_t n=0;
        const Color grid{.055f,.095f,.16f,1},grid2{.07f,.12f,.21f,1};
        // Fine engineering grid and corner baseline markers.
        for(int k=-10;k<=10;++k){
            const float x=static_cast<float>(k)*.1f;
            quad(mesh,n,x-.0008f,x+.0008f,-1,1,k%5==0?grid2:grid);
        }
        for(int k=-5;k<=5;++k){
            const float y=static_cast<float>(k)*.2f;
            quad(mesh,n,-1,1,y-.0013f,y+.0013f,k%5==0?grid2:grid);
        }
        constexpr Color steel{.10f,.23f,.43f,1},teal{.11f,.39f,.53f,1};
        ring(mesh,n,time*.3f,.79f,.782f,steel);
        ring(mesh,n,-time*.6f,.48f,.466f,teal);
        ring(mesh,n,time*.25f,.29f,.275f,{.23f,.64f,.76f,1});
        for(int k=0;k<6;++k){
            const float a=time*1.2f+tau*static_cast<float>(k)/6.f;
            auto tip=orbit(a,.74f),left=orbit(a-.065f,.61f),right=orbit(a+.065f,.61f);
            const Color c=k%2?Color{.4f,.8f,.97f,1}:Color{1,.65f,.26f,1};
            tri(mesh,n,tip,left,right,c);
        }
        auto f=dev.begin_frame({width,height}); if(!f)return 1;
        if(!dev.clear(f.value,bg)||!dev.draw(f.value,Primitive::triangles,std::span(mesh).first(n)))return 1;
        if(snap.value&&!dev.draw(f.value,Primitive::points,std::span(points).first(snap.value)))return 1;
        n=0;
        const float angle=time*1.5f;
        const Color cyan{.30f,.87f,.98f,1},indigo{.10f,.29f,.72f,1};
        const Color warm{1,.78f,.38f,1};
        for(int k=0;k<4;++k){
            const float a=angle+tau*static_cast<float>(k)/4;
            tri(mesh,n,{0,0},orbit(a,.22f),orbit(a+tau/4,.22f),mix(static_cast<float>(k)/3.f,cyan,indigo));
            tri(mesh,n,{0,0},orbit(-a,.11f),orbit(-a-tau/4,.11f),mix(static_cast<float>(k)/3.f,warm,cyan));
        }
        if(!dev.draw(f.value,Primitive::triangles,std::span(mesh).first(n))||
           !dev.read_rgba(f.value,rgba)||!dev.end_frame(f.value)){
            std::cerr<<"frame "<<frame<<": "<<dev.last_error()<<'\n';return 1;
        }
        unsigned non_background=0;
        for(std::size_t i=0;i<rgba.size();i+=4)
            if(std::abs(int(rgba[i])-6)>3||std::abs(int(rgba[i+1])-9)>3||std::abs(int(rgba[i+2])-19)>3)++non_background;
        non_background_min=std::min(non_background_min,non_background);
        const auto h=hash_rgba(rgba);
        if(frame==0)first_hash=h;
        else if(h!=prior_hash)++changed_frames;
        last_hash=prior_hash=h;
        for(unsigned y=height;y>0;--y)
            out.write(reinterpret_cast<const char*>(rgba.data()+(y-1)*width*4),width*4);
        if(!out)return 1;
    }
    out.close();
    if(!out||non_background_min<500||changed_frames<frames-10||first_hash==last_hash||peak<1000)return 1;
    std::cout<<"frames="<<frames<<"\nfps=60\nwidth="<<width<<"\nheight="<<height
             <<"\nchanged_frames="<<changed_frames<<"\nnon_background_pixels_min="<<non_background_min
             <<"\nparticle_peak="<<peak<<"\nfirst_rgba_fnv64="<<first_hash<<"\nlast_rgba_fnv64="<<last_hash<<"\nPASS\n";
}
