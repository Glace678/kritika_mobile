#pragma once
#include "core/contracts/i_vfx_particle.hpp"
#include <array>
#include <cmath>
#include <limits>

namespace kritika::vfx {
// Single-threaded deterministic, allocation-free runtime. Dense SoA compaction
// and fixed emitter slots; existing particles keep their spawn-time velocity.
class ParticlePool final:public IParticleSystem {
public:
    static constexpr std::size_t capacity=3500;
    static constexpr std::size_t emitter_capacity=128;

    [[nodiscard]] Result<EmitterHandle> create_emitter(const EmitterDesc& d) noexcept override {
        if(!valid(d.velocity)||!std::isfinite(d.lifetime_seconds)||d.lifetime_seconds<=0)
            return {{},Error::invalid_argument};
        for(std::size_t i=0;i<emitters_.size();++i){
            auto& s=emitters_[i];
            if(s.alive||s.gen==std::numeric_limits<u32>::max())continue;
            ++s.gen;
            s.desc=d; s.alive=true;
            return {{(static_cast<u64>(s.gen)<<32)|static_cast<u64>(i+1)},Error::ok};
        }
        return {{},Error::insufficient_capacity};
    }
    Status destroy_emitter(EmitterHandle h) noexcept override {
        auto* s=slot(h);
        if(!s) return {Error::invalid_handle};
        s->alive=false;
        return {};
    }
    [[nodiscard]] Result<u32> spawn(const SpawnRequest& r) noexcept override {
        const auto* s=slot(r.emitter);
        if(!s) return {0,Error::invalid_handle};
        if(!valid(r.origin)) return {0,Error::invalid_argument};
        if(r.count==0) return {0,Error::ok};
        u32 made=0;
        while(made<r.count && live_<capacity) {
            put(live_++,r.origin,s->desc,r.priority); ++made;
        }
        // Higher priority may replace lower priority particles in dense-index
        // order. Equal priority preserves existing particles. One scan maximum.
        if(made<r.count)for(std::size_t i=0;i<live_&&made<r.count;++i)
            if(priority_[i]<r.priority) {put(i,r.origin,s->desc,r.priority);++made;}
        // A partially fulfilled count is successful and observable by caller.
        return {made,made?Error::ok:Error::insufficient_capacity};
    }
    Status advance(float dt) noexcept override {
        if(!std::isfinite(dt)||dt<0)return {Error::invalid_argument};
        std::size_t dst=0;
        for(std::size_t src=0;src<live_;++src){
            const float remain=remaining_[src]-dt;
            if(remain<=0)continue;
            const Vec3 p{x_[src]+vx_[src]*dt,y_[src]+vy_[src]*dt,z_[src]+vz_[src]*dt};
            if(!valid(p))continue; // Numerical overflow cannot poison the render view.
            put(dst,p,EmitterDesc{{vx_[src],vy_[src],vz_[src]},remain,rgba_[src]},priority_[src]);
            ++dst;
        }
        live_=dst;
        return {};
    }
    [[nodiscard]] std::size_t live_count() const noexcept override{return live_;}
    [[nodiscard]] Result<std::size_t> snapshot(std::span<ParticleSnapshot> out) const noexcept {
        if(out.size()<live_)return {0,Error::insufficient_capacity};
        for(std::size_t i=0;i<live_;++i)out[i]={{x_[i],y_[i],z_[i]},remaining_[i],rgba_[i]};
        return {live_,Error::ok};
    }
private:
    struct Slot {EmitterDesc desc{}; u32 gen{}; bool alive{};};
    [[nodiscard]] static bool valid(Vec3 p) noexcept {
        return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z);
    }
    [[nodiscard]] Slot* slot(EmitterHandle h) noexcept {
        const auto low=static_cast<u32>(h.value);
        const auto gen=static_cast<u32>(h.value>>32);
        if(low==0||low>emitter_capacity||gen==0)return nullptr;
        Slot& s=emitters_[low-1];
        return s.alive&&s.gen==gen?&s:nullptr;
    }
    void put(std::size_t i,Vec3 p,const EmitterDesc& d,u8 priority) noexcept {
        x_[i]=p.x;y_[i]=p.y;z_[i]=p.z;
        vx_[i]=d.velocity.x;vy_[i]=d.velocity.y;vz_[i]=d.velocity.z;
        remaining_[i]=d.lifetime_seconds;rgba_[i]=d.rgba;priority_[i]=priority;
    }
    std::array<Slot,emitter_capacity> emitters_{};
    std::array<float,capacity> x_{},y_{},z_{},vx_{},vy_{},vz_{},remaining_{};
    std::array<u32,capacity> rgba_{};
    std::array<u8,capacity> priority_{};
    std::size_t live_{};
};
} // namespace kritika::vfx
