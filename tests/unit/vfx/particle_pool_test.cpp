#ifdef NDEBUG
#undef NDEBUG
#endif
#include "core/vfx/particle_pool.hpp"
#include <array>
#include <cassert>
#include <cmath>
#include <limits>
using namespace kritika;
using namespace kritika::vfx;
int main(){
    ParticlePool p;
    assert(!p.create_emitter({{},0,0}));
    const auto a=p.create_emitter({{2,0,0},1,0xff334455U});
    assert(a&&a.value);
    assert(p.spawn({a.value,{1,2,3},3501,0}).value==3500);
    assert(p.live_count()==3500);
    assert(p.spawn({a.value,{},1,0}).error==Error::insufficient_capacity);
    std::array<ParticleSnapshot,ParticlePool::capacity> s{};
    assert(p.snapshot(s)&&s.back().position.x==1);
    assert(p.snapshot(std::span<ParticleSnapshot>(s).first(1)).error==Error::insufficient_capacity);
    const auto b=p.create_emitter({{0,1,0},2,0xff887766U});
    assert(b&&p.spawn({b.value,{9,8,7},10,1}).value==10);
    assert(p.snapshot(s)&&s[0].rgba==0xff887766U&&s[10].rgba==0xff334455U);
    assert(p.advance(.5f));
    assert(p.snapshot(s)&&std::abs(s[0].position.y-8.5f)<.0001f&&std::abs(s[10].position.x-2)<.0001f);
    assert(!p.advance(std::numeric_limits<float>::infinity())&&p.live_count()==3500);
    assert(p.destroy_emitter(a.value));
    assert(!p.spawn({a.value,{},1,0}));
    const auto reused=p.create_emitter({{0,0,0},1,0});
    assert(reused&&reused.value.value!=a.value.value);
    assert(p.advance(.5f)&&p.live_count()==10);
    assert(p.advance(1.f)&&p.live_count()==0);
    assert(!p.destroy_emitter(a.value));
    std::array<EmitterHandle,ParticlePool::emitter_capacity-2> more{};
    for(auto& h:more){const auto made=p.create_emitter({}); assert(made);h=made.value;}
    assert(!p.create_emitter({}));
    assert(p.destroy_emitter(more.back()));
    assert(p.create_emitter({}));
}
