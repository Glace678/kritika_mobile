#include "core/world/authority_mirror.hpp"

#include <algorithm>
#include <cmath>

namespace kritika::world {
namespace {

[[nodiscard]] bool finite_between(float v, float low, float high) noexcept {
    return std::isfinite(v) && v >= low && v <= high;
}

[[nodiscard]] bool valid_snapshot(const EntitySnapshot& e) noexcept {
    constexpr float max_position = static_cast<float>(combat::world_bound / combat::units_per_meter);
    constexpr float max_velocity = 64.0F;
    if (e.id == 0 || static_cast<u8>(e.state) > static_cast<u8>(MotionState::disabled) ||
        (e.action == 0 && e.action_ticks != 0)) { return false; }
    return finite_between(e.position.x, -max_position, max_position) &&
           finite_between(e.position.y, 0.0F, max_position) &&
           finite_between(e.position.z, -max_position, max_position) &&
           finite_between(e.velocity.x, -max_velocity, max_velocity) &&
           finite_between(e.velocity.y, -max_velocity, max_velocity) &&
           finite_between(e.velocity.z, -max_velocity, max_velocity);
}

[[nodiscard]] Vec3 interpolate(Vec3 previous, Vec3 current, float alpha) noexcept {
    const auto interp = [alpha](float a, float b) {
        return std::clamp(std::lerp(a, b, alpha), std::min(a, b), std::max(a, b));
    };
    return {interp(previous.x, current.x), interp(previous.y, current.y), interp(previous.z, current.z)};
}

} // namespace

const EntitySnapshot* AuthorityMirror::find(std::span<const EntitySnapshot> data, EntityId id) noexcept {
    const auto it = std::lower_bound(data.begin(), data.end(), id,
        [](const EntitySnapshot& e, EntityId key) { return e.id < key; });
    return it != data.end() && it->id == id ? &*it : nullptr;
}

Status AuthorityMirror::apply(WorldSnapshotView incoming) noexcept {
    if (initialized_ && incoming.tick <= tick_) { return {Error::invalid_state}; }
    if (incoming.entities.size() > max_entities) { return {Error::insufficient_capacity}; }
    // Validate and sort in isolated fixed-size storage; incoming may itself be a borrowed view.
    std::array<EntitySnapshot, max_entities> validated{};
    std::size_t count = 0;
    for (const auto& e : incoming.entities) {
        if (!valid_snapshot(e)) { return {Error::invalid_argument}; }
        validated[count++] = e;
    }
    std::sort(validated.begin(), validated.begin() + static_cast<std::ptrdiff_t>(count),
              [](const EntitySnapshot& a, const EntitySnapshot& b) { return a.id < b.id; });
    for (std::size_t i = 1; i < count; ++i) {
        if (validated[i - 1].id == validated[i].id) { return {Error::invalid_argument}; }
    }

    previous_ = current_;
    previous_count_ = current_count_;
    current_ = validated;
    current_count_ = count;
    tick_ = incoming.tick;
    initialized_ = true;
    std::size_t retained = 0;
    for (std::size_t i = 0; i < pending_count_; ++i) {
        const auto& p = pending_[i];
        if (p.tick > tick_ && find(snapshot().entities, p.entity) != nullptr) {
            pending_[retained++] = p;
        }
    }
    pending_count_ = retained;
    return {};
}

Status AuthorityMirror::queue_intent(InputIntent intent) noexcept {
    if (!initialized_ || intent.tick <= tick_ || intent.tick - tick_ > max_intent_lead) {
        return {Error::invalid_state};
    }
    if (!combat::valid_intent(intent)) { return {Error::invalid_argument}; }
    if (find(snapshot().entities, intent.entity) == nullptr) { return {Error::invalid_handle}; }
    for (const auto& p : pending_intents()) {
        if (p.entity == intent.entity && p.tick == intent.tick) { return {Error::invalid_argument}; }
    }
    if (pending_count_ == pending_.size()) { return {Error::insufficient_capacity}; }
    pending_[pending_count_++] = intent;
    return {};
}

Result<EntitySnapshot> AuthorityMirror::sample(EntityId id, float alpha) const noexcept {
    if (!std::isfinite(alpha)) { return {{}, Error::invalid_argument}; }
    const auto* current = find(snapshot().entities, id);
    if (current == nullptr) { return {{}, Error::invalid_handle}; }
    const auto* old = find(std::span<const EntitySnapshot>{previous_}.first(previous_count_), id);
    if (old == nullptr) { return {*current, Error::ok}; }
    EntitySnapshot sampled = *current;
    const float clamped = std::clamp(alpha, 0.0F, 1.0F);
    sampled.position = interpolate(old->position, current->position, clamped);
    sampled.velocity = interpolate(old->velocity, current->velocity, clamped);
    return {sampled, Error::ok};
}

} // namespace kritika::world
