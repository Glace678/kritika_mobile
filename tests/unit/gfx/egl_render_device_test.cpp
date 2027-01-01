#ifdef NDEBUG
#undef NDEBUG
#endif
#include "core/gfx/egl_render_device.hpp"
#include <array>
#include <cassert>
#include <cmath>
#include <iostream>
using namespace kritika;
using namespace kritika::gfx;
int main(){
    EglRenderDevice d;
    assert(d.state()==RenderDeviceState::unavailable);
    assert(!d.begin_frame({64,64}));
    assert(!d.initialize({0,64}));
    if(!d.initialize({64,64})){std::cerr<<d.last_error()<<'\n';return 1;}
    IRenderDevice& base=d;
    const auto cap=d.capabilities();
    std::cout<<cap.egl_vendor<<" / "<<cap.gl_vendor<<" / "<<cap.renderer<<" / "<<cap.version<<'\n';
    assert(cap.context_version>=2);
    assert(!base.begin_frame({32,64}));
    auto f=base.begin_frame({64,64});assert(f&&f.value);
    assert(!base.begin_frame({64,64}));
    assert(!d.clear({f.value.value+1},{0,0,0,1}));
    assert(d.clear(f.value,{.12f,.20f,.36f,1}));
    const Color green{.2f,.85f,.45f,1};
    const std::array<Vertex,3> triangle{{{{-.7f,-.7f},green},{{.7f,-.7f},green},{{0,.7f},green}}};
    assert(!d.draw(f.value,Primitive::triangles,std::span(triangle).first(1)));
    assert(d.draw(f.value,Primitive::triangles,triangle));
    std::array<u8,64*64*4> pixels{};
    assert(!d.read_rgba(f.value,std::span(pixels).first(1)));
    assert(d.read_rgba(f.value,pixels));
    const auto match=[&](int x,int y,std::array<int,4> expected){
        for(std::size_t i=0;i<expected.size();++i)
            if(std::abs(static_cast<int>(pixels[static_cast<std::size_t>((y*64+x)*4)+i])-expected[i])>2)return false;
        return true;
    };
    assert(match(32,32,{51,217,115,255}));
    assert(match(2,2,{31,51,92,255}));
    assert(base.end_frame(f.value)&&base.state()==RenderDeviceState::idle);
    assert(!base.end_frame(f.value));
    auto g=base.begin_frame({64,64});assert(g&&g.value.value!=f.value.value);
    base.cancel_frame(f.value);assert(base.state()==RenderDeviceState::recording);
    base.cancel_frame(g.value);assert(base.state()==RenderDeviceState::idle);
    d.shutdown();assert(base.state()==RenderDeviceState::unavailable);
    assert(d.initialize({64,64}));
    auto h=base.begin_frame({64,64});assert(h&&h.value.value!=g.value.value);
    base.cancel_frame(h.value);
}
