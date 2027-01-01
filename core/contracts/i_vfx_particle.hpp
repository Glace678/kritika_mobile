#pragma once
#include "core/contracts/i_platform_mem.hpp"
namespace kritika {
struct EmitterHandle final { u64 value{}; explicit constexpr operator bool() const noexcept { return value!=0; } };
struct EmitterDesc final { Vec3 velocity{}; float lifetime_seconds{1}; u32 rgba{0xffffffffU}; };
struct SpawnRequest final { EmitterHandle emitter{}; Vec3 origin{}; u32 count{}; u8 priority{}; };
struct ParticleSnapshot final { Vec3 position{}; float remaining_seconds{}; u32 rgba{}; };
class IParticleSystem {
public:
    virtual ~IParticleSystem() = default;
    [[nodiscard]] virtual Result<EmitterHandle> create_emitter(const EmitterDesc&) noexcept = 0;
    virtual Status destroy_emitter(EmitterHandle) noexcept = 0;
    [[nodiscard]] virtual Result<u32> spawn(const SpawnRequest&) noexcept = 0;
    virtual Status advance(float delta_seconds) noexcept = 0;
    [[nodiscard]] virtual std::size_t live_count() const noexcept = 0;
};
static_assert(sizeof(EmitterHandle)==8);
} // namespace kritika
