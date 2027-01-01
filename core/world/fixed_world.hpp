#pragma once

#include "core/combat/fixed_motion.hpp"

#include <array>

namespace kritika::world {

inline constexpr std::size_t max_entities = 64;
inline constexpr std::size_t max_projectiles = 128;
inline constexpr std::size_t max_hit_events = max_entities + max_projectiles;

// Fixture-local, original tuning. Action elapsed ticks are actor-clock ticks,
// not world-clock ticks. A zero action id indicates no active action.
inline constexpr u32 action_duration = 10;
inline constexpr u32 projectile_lifetime = 120;
inline constexpr u32 hitstop_target_ticks = 4;
inline constexpr u32 hitstop_owner_ticks = 2;
inline constexpr u32 stagger_duration = 7;

using ProjectileId = u64;

struct ActorDebug final {
    SimulationTick actor_tick{};
    u32 hitstop_remaining{}, stagger_remaining{};
    bool grounded{};
    combat::FixedVec3 position{}, velocity{};
};

struct HitEvent final {
    SimulationTick tick{};
    EntityId owner{}, target{};
    ActionInstanceId action{};
    ProjectileId projectile{}; // 0 = melee hit
};

// Local deterministic authority for isolated original fixtures; never emits network
// packets. Online presentation consumes AuthorityMirror, not this simulation as authority.
class FixedStepWorld final : public ISimulation {
public:
    explicit FixedStepWorld(SimulationTick initial_tick = 0) noexcept : tick_(initial_tick) {}

    [[nodiscard]] Result<EntityId> spawn_actor(combat::FixedVec3 position) noexcept;
    [[nodiscard]] Status despawn_actor(EntityId id) noexcept;
    [[nodiscard]] Status step(std::span<const InputIntent> input) noexcept override;
    [[nodiscard]] WorldSnapshotView snapshot() const noexcept override {
        return {tick_, std::span<const EntitySnapshot>{snapshots_}.first(snapshot_count_)};
    }
    [[nodiscard]] std::span<const HitEvent> hits() const noexcept {
        return std::span<const HitEvent>{hits_}.first(hit_count_);
    }
    [[nodiscard]] Result<ActorDebug> actor_debug(EntityId id) const noexcept;
    [[nodiscard]] std::size_t projectile_count() const noexcept;
    [[nodiscard]] u64 deterministic_digest() const noexcept;

private:
    struct Actor final {
        EntityId id{};
        combat::FixedVec3 position{}, velocity{};
        combat::PlanarMove facing{combat::walk_per_tick, 0};
        ActionInstanceId action{};
        SimulationTick local_tick{};
        u32 action_elapsed{}, action_remaining{}, hitstop{}, stagger{};
        MotionState state{MotionState::idle};
    };
    struct Projectile final {
        ProjectileId id{};
        EntityId owner{};
        ActionInstanceId action{};
        combat::FixedVec3 position{}, velocity{};
        u32 lifetime{};
    };
    struct Attack final {
        EntityId owner{};
        ActionInstanceId action{};
        combat::FixedVec3 from{}, to{};
    };

    [[nodiscard]] std::size_t actor_index(EntityId id) const noexcept;
    void rebuild_snapshot() noexcept;
    [[nodiscard]] EntityId first_target(EntityId owner, combat::FixedVec3 from,
                                         combat::FixedVec3 to, i32 half) const noexcept;
    void record_hit(EntityId owner, EntityId target, ActionInstanceId action,
                    ProjectileId projectile) noexcept;
    void launch(const Attack& attack, combat::PlanarMove aim) noexcept;
    void advance_projectiles() noexcept;

    SimulationTick tick_{};
    EntityId last_entity_{};
    ActionInstanceId last_action_{};
    ProjectileId last_projectile_{};
    std::array<Actor, max_entities> actors_{};
    std::array<Projectile, max_projectiles> projectiles_{};
    std::array<EntitySnapshot, max_entities> snapshots_{};
    std::array<HitEvent, max_hit_events> hits_{};
    std::size_t snapshot_count_{}, hit_count_{};
};

} // namespace kritika::world
