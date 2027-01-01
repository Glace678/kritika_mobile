#pragma once
#include "core/contracts/i_platform_mem.hpp"
namespace kritika {
using EntityId = u64;
using ActionInstanceId = u64;
using SimulationTick = u64;
enum class MotionState : u8 { idle, moving, acting, airborne, staggered, disabled };
struct InputIntent final { EntityId entity{}; SimulationTick tick{}; Vec2 move{}; u32 buttons{}; };
struct EntitySnapshot final {
    EntityId id{}; ActionInstanceId action{}; Vec3 position{}, velocity{};
    MotionState state{MotionState::idle}; u32 action_ticks{};
};
// Snapshot is borrowed while the provider remains unchanged. It must not be retained
// across a step, reset or authoritative update.
struct WorldSnapshotView final { SimulationTick tick{}; std::span<const EntitySnapshot> entities{}; };
class ISimulation {
public:
    virtual ~ISimulation() = default;
    [[nodiscard]] virtual Status step(std::span<const InputIntent>) noexcept = 0;
    [[nodiscard]] virtual WorldSnapshotView snapshot() const noexcept = 0;
};
static_assert(sizeof(EntityId)==8 && sizeof(ActionInstanceId)==8);
} // namespace kritika
