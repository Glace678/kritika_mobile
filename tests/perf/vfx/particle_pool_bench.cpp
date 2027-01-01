#ifdef NDEBUG
#undef NDEBUG
#endif
#include "core/vfx/particle_pool.hpp"
#include <array>
#include <atomic>
#include <cstdlib>
#include <new>
#include <cassert>
#include <chrono>
#include <cstdio>
namespace { std::atomic<std::size_t> allocations{0}; }
void* operator new(std::size_t n){
    ++allocations;
    if(void* p=std::malloc(n?n:1))return p;
    throw std::bad_alloc{};
}
void* operator new[](std::size_t n){return ::operator new(n);}
void operator delete(void* p) noexcept{std::free(p);}
void operator delete[](void* p) noexcept{std::free(p);}
void operator delete(void* p,std::size_t) noexcept{std::free(p);}
void operator delete[](void* p,std::size_t) noexcept{std::free(p);}
using namespace kritika;
using namespace kritika::vfx;
int main(){
    ParticlePool p;
    auto e=p.create_emitter({{.1f,.2f,.3f},2.f,0xabcdefFFU}); assert(e);
    std::array<ParticleSnapshot,ParticlePool::capacity> view{};
    constexpr int ticks=6000;
    const auto t0=std::chrono::steady_clock::now();
    const auto alloc_before=allocations.load();
    std::size_t updates=0;
    for(int k=0;k<ticks;++k){
        const auto n=ParticlePool::capacity-p.live_count();
        if(n)assert(p.spawn({e.value,{},static_cast<u32>(n),1}).value==n);
        assert(p.live_count()==3500);
        updates+=p.live_count();
        assert(p.advance(1.0f/60));
        assert(p.snapshot(view));
    }
    const auto allocated=allocations.load()-alloc_before;
    assert(allocated==0);
    const auto us=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-t0).count();
    std::printf("ticks=%d updates=%zu elapsed_us=%lld capacity=%zu cxx_new_calls=%zu\n",ticks,updates,static_cast<long long>(us),ParticlePool::capacity,allocated);
}
