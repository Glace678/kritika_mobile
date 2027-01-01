#pragma once

// Presentation-side storage for trusted authoritative updates. Intent queuing
// never changes authoritative entity fields, and interpolation is read-only.
#include "core/world/fixed_world.hpp"

namespace kritika::world {

inline constexpr std::size_t max_pending_intents = 256;
inline constexpr SimulationTick max_intent_lead = 240;

class AuthorityMirror final {
public:
    [[nodiscard]] Status apply(WorldSnapshotView incoming) noexcept;
    [[nodiscard]] Status queue_intent(InputIntent intent) noexcept;
    [[nodiscard]] WorldSnapshotView snapshot() const noexcept {
        return {tick_, std::span<const EntitySnapshot>{current_}.first(current_count_)};
    }
    [[nodiscard]] std::span<const InputIntent> pending_intents() const noexcept {
        return std::span<const InputIntent>{pending_}.first(pending_count_);
    }
    // alpha is clamped to [0,1]; nonfinite alpha is rejected. Newly appearing
    // entities sample current position directly, because no previous state exists.
    [[nodiscard]] Result<EntitySnapshot> sample(EntityId id, float alpha) const noexcept;
    [[nodiscard]] bool initialized() const noexcept { return initialized_; }

private:
    [[nodiscard]] static const EntitySnapshot* find(std::span<const EntitySnapshot> data, EntityId id) noexcept;
    bool initialized_{false};
    SimulationTick tick_{};
    std::array<EntitySnapshot, max_entities> current_{}, previous_{};
    std::array<InputIntent, max_pending_intents> pending_{};
    std::size_t current_count_{}, previous_count_{}, pending_count_{};
};

} // namespace kritika::world
