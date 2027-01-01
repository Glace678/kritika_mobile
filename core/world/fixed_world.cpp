#include "core/world/fixed_world.hpp"

#include <algorithm>
#include <limits>

namespace kritika::world {
using namespace combat;

namespace {
constexpr i32 actor_half = 400;
constexpr i32 actor_y_offset = 400;
constexpr i32 projectile_radius = 64;
constexpr i32 melee_reach = 768;

[[nodiscard]] constexpr FixedVec3 shifted(FixedVec3 p, i32 dx, i32 dy, i32 dz) noexcept {
    return {clip_axis(static_cast<i64>(p.x) + dx, -world_bound, world_bound),
            clip_axis(static_cast<i64>(p.y) + dy, 0, world_bound),
            clip_axis(static_cast<i64>(p.z) + dz, -world_bound, world_bound)};
}

struct Digest {
    u64 value{14695981039346656037ULL};
    void add(u64 v) noexcept {
        for (unsigned i = 0; i < 8; ++i) {
            value ^= (v >> (i * 8U)) & 0xffU;
            value *= 1099511628211ULL;
        }
    }
    void xyz(FixedVec3 v) noexcept {
        add(static_cast<u32>(v.x)); add(static_cast<u32>(v.y)); add(static_cast<u32>(v.z));
    }
};
} // namespace

std::size_t FixedStepWorld::actor_index(EntityId id) const noexcept {
    if (id != 0) {
        for (std::size_t i = 0; i < actors_.size(); ++i) {
            if (actors_[i].id == id) { return i; }
        }
    }
    return actors_.size();
}

Result<EntityId> FixedStepWorld::spawn_actor(FixedVec3 position) noexcept {
    if (!valid_position(position)) { return {0, Error::invalid_argument}; }
    if (last_entity_ == std::numeric_limits<EntityId>::max()) {
        return {0, Error::insufficient_capacity};
    }
    for (auto& actor : actors_) {
        if (actor.id != 0) { continue; }
        actor = {};
        actor.id = ++last_entity_;
        actor.position = position;
        actor.state = position.y == 0 ? MotionState::idle : MotionState::airborne;
        rebuild_snapshot();
        return {actor.id, Error::ok};
    }
    return {0, Error::insufficient_capacity};
}

Status FixedStepWorld::despawn_actor(EntityId id) noexcept {
    const auto index = actor_index(id);
    if (index == actors_.size()) { return {Error::invalid_handle}; }
    actors_[index] = {};
    for (auto& projectile : projectiles_) {
        if (projectile.owner == id) { projectile = {}; }
    }
    hit_count_ = 0;
    rebuild_snapshot();
    return {};
}

void FixedStepWorld::rebuild_snapshot() noexcept {
    snapshot_count_ = 0;
    for (const auto& a : actors_) {
        if (a.id == 0) { continue; }
        snapshots_[snapshot_count_++] = {a.id, a.action, meters(a.position), meters_per_second(a.velocity),
                                          a.state, a.action_elapsed};
    }
    std::sort(snapshots_.begin(), snapshots_.begin() + static_cast<std::ptrdiff_t>(snapshot_count_),
              [](const EntitySnapshot& a, const EntitySnapshot& b) { return a.id < b.id; });
}

Result<ActorDebug> FixedStepWorld::actor_debug(EntityId id) const noexcept {
    const auto index = actor_index(id);
    if (index == actors_.size()) { return {{}, Error::invalid_handle}; }
    const auto& a = actors_[index];
    return {{a.local_tick, a.hitstop, a.stagger, a.position.y == 0, a.position, a.velocity}, Error::ok};
}

std::size_t FixedStepWorld::projectile_count() const noexcept {
    std::size_t count = 0;
    for (const auto& p : projectiles_) { if (p.id != 0) { ++count; } }
    return count;
}

Status FixedStepWorld::step(std::span<const InputIntent> input) noexcept {
    if (tick_ == std::numeric_limits<SimulationTick>::max()) { return {Error::invalid_state}; }
    if (input.size() > max_entities) { return {Error::insufficient_capacity}; }
    const auto next_tick = tick_ + 1;
    std::array<const InputIntent*, max_entities> indexed{};
    std::size_t actions = 0;
    std::size_t launches = 0;
    for (const auto& intent : input) {
        if (!valid_intent(intent) || intent.tick != next_tick) { return {Error::invalid_argument}; }
        const auto index = actor_index(intent.entity);
        if (index == actors_.size() || indexed[index] != nullptr) { return {Error::invalid_handle}; }
        indexed[index] = &intent;
        const auto& a = actors_[index];
        if (a.hitstop != 0 || a.stagger != 0 || a.action_remaining != 0 ||
            (intent.buttons & (act_button | launch_button)) == 0) { continue; }
        ++actions;
        if ((intent.buttons & launch_button) != 0) { ++launches; }
    }
    if (actions > std::numeric_limits<ActionInstanceId>::max() - last_action_ ||
        launches > std::numeric_limits<ProjectileId>::max() - last_projectile_ ||
        launches > max_projectiles - projectile_count()) {
        return {Error::insufficient_capacity}; // entire step remains unchanged
    }

    tick_ = next_tick;
    hit_count_ = 0;
    std::array<Attack, max_entities> melee{};
    std::size_t melee_count = 0;
    for (std::size_t i = 0; i < actors_.size(); ++i) {
        auto& a = actors_[i];
        if (a.id == 0) { continue; }
        if (a.hitstop > 0) {
            --a.hitstop;
            continue; // actor clock, movement, action and stagger timers freeze
        }
        ++a.local_tick;
        const auto* intent = indexed[i];
        const u32 buttons = intent == nullptr ? 0 : intent->buttons;
        const auto movement = intent == nullptr ? PlanarMove{} : quantized_move(intent->move);
        const bool was_staggered = a.stagger > 0;
        if (was_staggered) {
            --a.stagger;
            a.velocity.x = 0; a.velocity.z = 0;
        } else if (a.action_remaining == 0) {
            if (movement.x != 0 || movement.z != 0) { a.facing = movement; }
            if ((buttons & (act_button | launch_button)) != 0) {
                a.action = ++last_action_;
                a.action_remaining = action_duration;
                a.action_elapsed = 0;
                // Direction is scaled by its dominant Manhattan length, so slow stick
                // movement still chooses a full-range attack. All products bounded.
                const i32 aim_length = std::abs(a.facing.x) + std::abs(a.facing.z);
                const auto origin = shifted(a.position, 0, actor_y_offset, 0);
                const auto endpoint = shifted(origin, a.facing.x * melee_reach / aim_length, 0,
                                               a.facing.z * melee_reach / aim_length);
                const Attack attack{a.id, a.action, origin, endpoint};
                if ((buttons & launch_button) != 0) { launch(attack, a.facing); }
                else { melee[melee_count++] = attack; }
            }
            a.velocity.x = a.action_remaining == 0 ? movement.x : 0;
            a.velocity.z = a.action_remaining == 0 ? movement.z : 0;
        } else {
            a.velocity.x = 0; a.velocity.z = 0;
        }

        const bool jumping = a.action_remaining == 0 && !was_staggered && (buttons & jump_button) != 0;
        integrate_body(a.position, a.velocity, jumping);

        if (a.action_remaining > 0) {
            ++a.action_elapsed; --a.action_remaining;
            if (a.action_remaining == 0) { a.action = 0; a.action_elapsed = 0; }
        }
        if (a.stagger > 0) { a.state = MotionState::staggered; }
        else if (a.action_remaining > 0) { a.state = MotionState::acting; }
        else if (a.position.y > 0) { a.state = MotionState::airborne; }
        else if (a.velocity.x != 0 || a.velocity.z != 0) { a.state = MotionState::moving; }
        else { a.state = MotionState::idle; }
    }

    // Attacks resolve only after every actor has advanced this world tick.
    for (std::size_t i = 0; i < melee_count; ++i) {
        const auto& attack = melee[i];
        const auto target = first_target(attack.owner, attack.from, attack.to, actor_half);
        if (target != 0) { record_hit(attack.owner, target, attack.action, 0); }
    }
    advance_projectiles();
    rebuild_snapshot();
    return {};
}

void FixedStepWorld::launch(const Attack& attack, PlanarMove aim) noexcept {
    const i32 aim_length = std::abs(aim.x) + std::abs(aim.z);
    for (auto& p : projectiles_) {
        if (p.id != 0) { continue; }
        p = {++last_projectile_, attack.owner, attack.action, attack.from,
             {aim.x * projectile_per_tick / aim_length, 0, aim.z * projectile_per_tick / aim_length},
             projectile_lifetime};
        return;
    }
    // The step preflight reserves all required slots; this branch is unreachable.
}

EntityId FixedStepWorld::first_target(EntityId owner, FixedVec3 from, FixedVec3 to, i32 half) const noexcept {
    EntityId target = 0;
    Fraction best{1, 1};
    for (const auto& a : actors_) {
        if (a.id == 0 || a.id == owner) { continue; }
        const FixedVec3 center{a.position.x, a.position.y + actor_y_offset, a.position.z};
        const auto hit = sweep_box(from, to, center, half);
        if (hit.hit && (target == 0 || fraction_less(hit.time, best) ||
            (!fraction_less(best, hit.time) && a.id < target))) {
            target = a.id; best = hit.time;
        }
    }
    return target;
}

void FixedStepWorld::record_hit(EntityId owner, EntityId target, ActionInstanceId action,
                                ProjectileId projectile) noexcept {
    // At most one hit per new melee and per active projectile in a step, so capacity is exact.
    hits_[hit_count_++] = {tick_, owner, target, action, projectile};
    const auto oi = actor_index(owner);
    if (oi != actors_.size()) { actors_[oi].hitstop = std::max(actors_[oi].hitstop, hitstop_owner_ticks); }
    const auto ti = actor_index(target);
    if (ti != actors_.size()) {
        auto& a = actors_[ti];
        a.hitstop = std::max(a.hitstop, hitstop_target_ticks);
        a.stagger = std::max(a.stagger, stagger_duration);
        a.action = 0; a.action_elapsed = 0; a.action_remaining = 0;
        a.velocity.x = 0; a.velocity.z = 0;
        a.state = MotionState::staggered;
    }
}

void FixedStepWorld::advance_projectiles() noexcept {
    for (auto& p : projectiles_) {
        if (p.id == 0) { continue; }
        const auto previous = p.position;
        const auto next = shifted(previous, p.velocity.x, p.velocity.y, p.velocity.z);
        const auto target = first_target(p.owner, previous, next, actor_half + projectile_radius);
        if (target != 0) {
            record_hit(p.owner, target, p.action, p.id);
            p = {};
            continue;
        }
        if (--p.lifetime == 0 || (previous.x == next.x && previous.y == next.y && previous.z == next.z)) {
            p = {};
            continue;
        }
        p.position = next;
    }
}

u64 FixedStepWorld::deterministic_digest() const noexcept {
    Digest d;
    d.add(tick_); d.add(last_entity_); d.add(last_action_); d.add(last_projectile_);
    for (const auto& a : actors_) {
        d.add(a.id);
        if (a.id == 0) { continue; }
        d.xyz(a.position); d.xyz(a.velocity);
        d.add(static_cast<u32>(a.facing.x)); d.add(static_cast<u32>(a.facing.z));
        d.add(a.action); d.add(a.local_tick);
        d.add(a.action_elapsed); d.add(a.action_remaining); d.add(a.hitstop); d.add(a.stagger);
        d.add(static_cast<u8>(a.state));
    }
    for (const auto& p : projectiles_) {
        d.add(p.id);
        if (p.id == 0) { continue; }
        d.add(p.owner); d.add(p.action); d.xyz(p.position); d.xyz(p.velocity); d.add(p.lifetime);
    }
    d.add(hit_count_);
    for (const auto& h : hits()) {
        d.add(h.tick); d.add(h.owner); d.add(h.target); d.add(h.action); d.add(h.projectile);
    }
    return d.value;
}
} // namespace kritika::world
