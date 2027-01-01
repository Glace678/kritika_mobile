#include "core/world/authority_mirror.hpp"

#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <new>

namespace {
std::size_t allocations{};
}

// Count ordinary allocations in the actual GCC host implementation of step.
void* operator new(std::size_t count) {
    ++allocations;
    if (void* memory = std::malloc(count == 0 ? 1 : count)) { return memory; }
    throw std::bad_alloc();
}
void* operator new[](std::size_t count) { return ::operator new(count); }
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete[](void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }
void operator delete[](void* memory, std::size_t) noexcept { std::free(memory); }

namespace {
using namespace kritika;
namespace c = combat;
namespace w = world;
std::size_t checks{}, failures{};
#define CHECK(...) do { ++checks; if (!(__VA_ARGS__)) { ++failures; std::fprintf(stderr, "line %d failed: %s\n", __LINE__, #__VA_ARGS__); } } while(false)

const EntitySnapshot* entity(WorldSnapshotView s, EntityId id) {
    for (const auto& e : s.entities) { if (e.id == id) { return &e; } }
    return nullptr;
}
Status input(w::FixedStepWorld& worlds, EntityId id, Vec2 move = {}, u32 buttons = 0) {
    const std::array<InputIntent, 1> intent{{{id, worlds.snapshot().tick + 1, move, buttons}}};
    return worlds.step(intent);
}

void test_capacity_and_transactions() {
    w::FixedStepWorld worlds;
    CHECK(!worlds.spawn_actor({0, -1, 0}));
    std::array<EntityId, w::max_entities> ids{};
    for (std::size_t i = 0; i < ids.size(); ++i) {
        const auto r = worlds.spawn_actor({static_cast<i32>(i * 1000), 0, 0});
        CHECK(r);
        ids[i] = r.value;
        CHECK(r.value == static_cast<EntityId>(i) + 1);
    }
    const auto digest_full = worlds.deterministic_digest();
    CHECK(worlds.spawn_actor({}).error == Error::insufficient_capacity);
    CHECK(worlds.deterministic_digest() == digest_full);
    CHECK(worlds.despawn_actor(ids[5]));
    const auto reuse = worlds.spawn_actor({});
    CHECK(reuse && reuse.value > ids.back());
    CHECK(!entity(worlds.snapshot(), ids[5]));
    CHECK(worlds.snapshot().entities.back().id == reuse.value);
    CHECK(worlds.despawn_actor(ids[5]).error == Error::invalid_handle);
    const auto before = worlds.deterministic_digest();
    const auto bad = [&](std::span<const InputIntent> intents) {
        CHECK(!worlds.step(intents));
        CHECK(worlds.deterministic_digest() == before);
    };
    const auto nan = std::numeric_limits<float>::quiet_NaN();
    const std::array<InputIntent, 8> malformed{{
        {ids[0], 0, {}, 0}, {ids[0], 2, {}, 0}, {ids[0], 1, {nan, 0}, 0},
        {ids[0], 1, {2, 0}, 0}, {ids[0], 1, {}, 0x100U}, {ids[0], 1, {}, c::act_button | c::launch_button},
        {0, 1, {}, 0}, {ids[5], 1, {}, 0},
    }};
    for (const auto& intent : malformed) { bad(std::span<const InputIntent>{&intent, 1}); }
    const std::array<InputIntent, 2> duplicate{{{ids[0], 1, {}, 0}, {ids[0], 1, {}, 0}}};
    bad(duplicate);
    CHECK(worlds.step({}));
    CHECK(worlds.snapshot().tick == 1);
    w::FixedStepWorld max_tick(std::numeric_limits<SimulationTick>::max());
    CHECK(max_tick.step({}).error == Error::invalid_state);
}

void test_movement_and_actions() {
    w::FixedStepWorld worlds;
    const auto a = worlds.spawn_actor({});
    CHECK(a);
    for (int i = 0; i < 60; ++i) { CHECK(input(worlds, a.value, {1, 0})); }
    const auto actor = worlds.actor_debug(a.value);
    CHECK(actor && actor.value.position.x == 60 * c::walk_per_tick && actor.value.actor_tick == 60);
    CHECK(entity(worlds.snapshot(), a.value)->state == MotionState::moving);
    CHECK(input(worlds, a.value, {}, c::jump_button));
    CHECK(entity(worlds.snapshot(), a.value)->state == MotionState::airborne);
    for (int i = 0; i < 100; ++i) { CHECK(input(worlds, a.value)); }
    CHECK(worlds.actor_debug(a.value).value.grounded);
    CHECK(input(worlds, a.value, {}, c::act_button));
    const auto initial_action = entity(worlds.snapshot(), a.value)->action;
    CHECK(initial_action != 0 && entity(worlds.snapshot(), a.value)->action_ticks == 1);
    for (u32 i = 1; i < w::action_duration; ++i) { CHECK(input(worlds, a.value)); }
    CHECK(entity(worlds.snapshot(), a.value)->action == 0);
    CHECK(input(worlds, a.value, {}, c::launch_button));
    CHECK(entity(worlds.snapshot(), a.value)->action > initial_action);
    CHECK(worlds.projectile_count() == 1);
    for (u32 i = 0; i < w::projectile_lifetime; ++i) { CHECK(worlds.step({})); }
    CHECK(worlds.projectile_count() == 0);
}

void test_hits_and_clock_separation() {
    w::FixedStepWorld worlds;
    const auto a = worlds.spawn_actor({});
    const auto b = worlds.spawn_actor({1000, 0, 0});
    CHECK(a && b);
    CHECK(input(worlds, a.value, {}, c::act_button));
    CHECK(worlds.hits().size() == 1);
    if (worlds.hits().empty()) { return; }
    const auto hit = worlds.hits()[0];
    CHECK(hit.tick == 1 && hit.owner == a.value && hit.target == b.value && hit.action != 0 && hit.projectile == 0);
    const auto source = worlds.actor_debug(a.value).value;
    const auto target = worlds.actor_debug(b.value).value;
    CHECK(source.hitstop_remaining == w::hitstop_owner_ticks);
    CHECK(target.hitstop_remaining == w::hitstop_target_ticks);
    CHECK(entity(worlds.snapshot(), b.value)->state == MotionState::staggered);
    CHECK(input(worlds, b.value, {1, 0}));
    CHECK(worlds.snapshot().tick == 2);
    CHECK(worlds.actor_debug(a.value).value.actor_tick == source.actor_tick);
    CHECK(worlds.actor_debug(b.value).value.actor_tick == target.actor_tick);
    CHECK(worlds.actor_debug(b.value).value.position.x == target.position.x);
    CHECK(entity(worlds.snapshot(), a.value)->action_ticks == 1);
    for (u32 i = 1; i < w::hitstop_target_ticks; ++i) { CHECK(worlds.step({})); }
    CHECK(worlds.actor_debug(b.value).value.hitstop_remaining == 0);
    CHECK(worlds.actor_debug(b.value).value.actor_tick == target.actor_tick);
    CHECK(worlds.step({}));
    CHECK(worlds.actor_debug(b.value).value.actor_tick == target.actor_tick + 1);
    CHECK(worlds.actor_debug(b.value).value.stagger_remaining == w::stagger_duration - 1);

    w::FixedStepWorld projectiles;
    const auto from = projectiles.spawn_actor({});
    const auto far = projectiles.spawn_actor({3000, 0, 0});
    const auto near = projectiles.spawn_actor({2000, 0, 0});
    CHECK(from && far && near);
    CHECK(input(projectiles, from.value, {}, c::launch_button));
    const auto action_id = entity(projectiles.snapshot(), from.value)->action;
    bool found = false;
    for (int i = 0; i < 50 && !found; ++i) {
        CHECK(projectiles.step({}));
        if (projectiles.hits().empty()) { continue; }
        const auto p = projectiles.hits()[0];
        CHECK(p.owner == from.value && p.target == near.value && p.projectile != 0 && p.action == action_id);
        CHECK(projectiles.projectile_count() == 0);
        found = true;
    }
    CHECK(found);
}

void test_projectile_capacity() {
    w::FixedStepWorld worlds;
    std::array<InputIntent, w::max_entities> intents{};
    for (std::size_t i = 0; i < intents.size(); ++i) {
        const auto e = worlds.spawn_actor({-100000, 0, static_cast<i32>(i * 2000)});
        CHECK(e);
        intents[i] = {e.value, 1, {}, c::launch_button};
    }
    CHECK(worlds.step(intents));
    CHECK(worlds.projectile_count() == w::max_entities);
    for (u32 i = 1; i < w::action_duration; ++i) { CHECK(worlds.step({})); }
    for (auto& i : intents) { i.tick = worlds.snapshot().tick + 1; }
    CHECK(worlds.step(intents));
    CHECK(worlds.projectile_count() == w::max_projectiles);
    for (u32 i = 1; i < w::action_duration; ++i) { CHECK(worlds.step({})); }
    for (auto& i : intents) { i.tick = worlds.snapshot().tick + 1; }
    const auto before = worlds.deterministic_digest();
    CHECK(worlds.step(intents).error == Error::insufficient_capacity);
    CHECK(worlds.deterministic_digest() == before);
    for (u32 i = 0; i < w::projectile_lifetime; ++i) { CHECK(worlds.step({})); }
    CHECK(worlds.projectile_count() == 0);
}

void test_authority_mirror() {
    w::AuthorityMirror mirror;
    CHECK(!mirror.initialized());
    CHECK(!mirror.queue_intent({1, 1, {}, 0}));
    std::array<EntitySnapshot, 2> snap{{
        {2, 0, {20, 0, 0}, {}, MotionState::idle, 0},
        {1, 0, {0, 0, 0}, {}, MotionState::idle, 0},
    }};
    CHECK(mirror.apply({10, snap}));
    CHECK(mirror.initialized() && mirror.snapshot().entities[0].id == 1);
    CHECK(!mirror.apply({10, snap}));
    CHECK(!mirror.queue_intent({1, 10, {}, 0}));
    CHECK(!mirror.queue_intent({1, 251, {}, 0}));
    CHECK(!mirror.queue_intent({3, 11, {}, 0}));
    CHECK(mirror.queue_intent({1, 11, {1, 0}, c::act_button}));
    CHECK(!mirror.queue_intent({1, 11, {}, 0}));
    CHECK(mirror.queue_intent({2, 12, {}, 0}));
    CHECK(mirror.queue_intent({1, 13, {}, 0}));
    CHECK(mirror.pending_intents().size() == 3);
    CHECK(mirror.snapshot().entities[0].position.x == 0 && mirror.snapshot().entities[0].action == 0);
    snap[0].id = 1;
    CHECK(!mirror.apply({11, snap}));
    CHECK(mirror.snapshot().tick == 10 && mirror.pending_intents().size() == 3);
    snap[0].id = 2;
    snap[0].position.x = std::numeric_limits<float>::quiet_NaN();
    CHECK(!mirror.apply({11, snap}));
    CHECK(mirror.snapshot().tick == 10);
    const std::array<EntitySnapshot, 2> next{{
        {1, 22, {10, 2, -10}, {4, 0, 0}, MotionState::acting, 3},
        {3, 0, {30, 0, 0}, {}, MotionState::idle, 0},
    }};
    CHECK(mirror.apply({11, next}));
    CHECK(mirror.pending_intents().size() == 1 && mirror.pending_intents()[0].tick == 13);
    const auto mid = mirror.sample(1, 0.5F);
    CHECK(mid && mid.value.position.x == 5 && mid.value.position.y == 1 && mid.value.position.z == -5);
    CHECK(mid.value.velocity.x == 2 && mid.value.action == 22 && mid.value.action_ticks == 3);
    CHECK(mirror.sample(1, -10).value.position.x == 0);
    CHECK(mirror.sample(1, 10).value.position.x == 10);
    CHECK(mirror.sample(3, 0.1F).value.position.x == 30);
    CHECK(!mirror.sample(1, std::numeric_limits<float>::infinity()));
    CHECK(!mirror.sample(2, 0.5F));
    CHECK(mirror.snapshot().entities[0].position.x == 10); // sampling never changes authority
    CHECK(mirror.apply({12, next}));
    for (SimulationTick t = 14; t < 14 + 128; ++t) { CHECK(mirror.queue_intent({1, t, {}, 0})); }
    for (SimulationTick t = 13; t < 13 + 127; ++t) { CHECK(mirror.queue_intent({3, t, {}, 0})); }
    CHECK(mirror.pending_intents().size() == w::max_pending_intents);
    CHECK(mirror.queue_intent({3, 140, {}, 0}).error == Error::insufficient_capacity);
    CHECK(mirror.apply({std::numeric_limits<SimulationTick>::max(), std::span<const EntitySnapshot>{}}));
    CHECK(mirror.pending_intents().empty());
    CHECK(!mirror.queue_intent({1, 0, {}, 0}));
}

void test_long_deterministic_replay_and_allocations() {
    w::FixedStepWorld one, two;
    const auto a = one.spawn_actor({-1000, 0, 0});
    const auto b = one.spawn_actor({1000, 0, 0});
    CHECK(a && b && two.spawn_actor({-1000, 0, 0}) && two.spawn_actor({1000, 0, 0}));
    std::size_t hits = 0;
    const auto baseline_allocations = allocations;
    for (SimulationTick t = 1; t <= 36000; ++t) {
        const float dir = t % 150 < 75 ? 1.0F : -1.0F;
        const u32 ab = t % 19 == 0 ? c::launch_button : (t % 43 == 0 ? c::jump_button : 0U);
        const u32 bb = t % 17 == 0 ? c::act_button : 0U;
        const InputIntent ia{a.value, t, {dir, 0}, ab};
        const InputIntent ib{b.value, t, {-dir, 0}, bb};
        const std::array<InputIntent, 2> forward{ia, ib}, reversed{ib, ia};
        CHECK(one.step(forward));
        CHECK(two.step(reversed));
        CHECK(one.deterministic_digest() == two.deterministic_digest());
        hits += one.hits().size();
        CHECK(one.snapshot().tick == t && one.snapshot().entities.size() == 2);
        for (const auto& e : one.snapshot().entities) {
            CHECK(std::isfinite(e.position.x) && std::isfinite(e.position.y) && std::isfinite(e.position.z));
            CHECK(e.position.y >= 0 && e.position.y <= 512 && std::abs(e.position.x) <= 512 && std::abs(e.position.z) <= 512);
        }
    }
    CHECK(hits > 0);
    CHECK(allocations == baseline_allocations);
    std::printf("36,000-tick replay digest=%016llx hits=%zu ordinary allocations=%zu\n",
                static_cast<unsigned long long>(one.deterministic_digest()), hits, allocations - baseline_allocations);
}

} // namespace

int main() {
    test_capacity_and_transactions();
    test_movement_and_actions();
    test_hits_and_clock_separation();
    test_projectile_capacity();
    test_authority_mirror();
    test_long_deterministic_replay_and_allocations();
    std::printf("fixed_world: %zu checks, %zu failures\n", checks, failures);
    return failures ? 1 : 0;
}
