#pragma once

// Original fixed-point fixture mechanics. No application-specific action tables.
#include "core/contracts/i_combat_world.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace kritika::combat {

inline constexpr i32 units_per_meter = 1024;
inline constexpr i32 ticks_per_second = 60;
inline constexpr i32 world_bound = 512 * units_per_meter;
inline constexpr i32 walk_per_tick = 64;
inline constexpr i32 gravity_per_tick = 3;
inline constexpr i32 jump_per_tick = 54;
inline constexpr i32 max_fall_per_tick = 128;
inline constexpr i32 projectile_per_tick = 96;
inline constexpr u32 jump_button = 1U;
inline constexpr u32 act_button = 2U;
inline constexpr u32 launch_button = 4U;
inline constexpr u32 input_mask = jump_button | act_button | launch_button;

struct FixedVec3 final { i32 x{}, y{}, z{}; };
struct PlanarMove final { i32 x{}, z{}; };

[[nodiscard]] inline bool valid_intent(const InputIntent& intent) noexcept {
    return intent.entity != 0 && std::isfinite(intent.move.x) && std::isfinite(intent.move.y) &&
           intent.move.x >= -1.0F && intent.move.x <= 1.0F &&
           intent.move.y >= -1.0F && intent.move.y <= 1.0F &&
           (intent.buttons & ~input_mask) == 0 &&
           (intent.buttons & (act_button | launch_button)) != (act_button | launch_button);
}

[[nodiscard]] constexpr bool valid_position(FixedVec3 v) noexcept {
    return v.x >= -world_bound && v.x <= world_bound && v.y >= 0 && v.y <= world_bound &&
           v.z >= -world_bound && v.z <= world_bound;
}

[[nodiscard]] constexpr i32 clip_axis(i64 value, i32 min, i32 max) noexcept {
    return static_cast<i32>(std::clamp(value, static_cast<i64>(min), static_cast<i64>(max)));
}

[[nodiscard]] inline PlanarMove quantized_move(Vec2 move) noexcept {
    // Validate before conversion; no undefined float-to-integer conversion on public use.
    if (!std::isfinite(move.x) || !std::isfinite(move.y)) { return {}; }
    const i32 x = static_cast<i32>(std::clamp(move.x, -1.0F, 1.0F) * static_cast<float>(walk_per_tick));
    const i32 z = static_cast<i32>(std::clamp(move.y, -1.0F, 1.0F) * static_cast<float>(walk_per_tick));
    const i32 sum = std::abs(x) + std::abs(z);
    if (sum <= walk_per_tick) { return {x, z}; }
    // Integer Manhattan limit avoids diagonal overspeed and floating-point sqrt.
    return {x * walk_per_tick / sum, z * walk_per_tick / sum};
}

[[nodiscard]] constexpr Vec3 meters(FixedVec3 position) noexcept {
    constexpr float scale = 1.0F / static_cast<float>(units_per_meter);
    return {static_cast<float>(position.x) * scale, static_cast<float>(position.y) * scale,
            static_cast<float>(position.z) * scale};
}

[[nodiscard]] constexpr Vec3 meters_per_second(FixedVec3 velocity) noexcept {
    constexpr float scale = static_cast<float>(ticks_per_second) / static_cast<float>(units_per_meter);
    return {static_cast<float>(velocity.x) * scale, static_cast<float>(velocity.y) * scale,
            static_cast<float>(velocity.z) * scale};
}

inline void integrate_body(FixedVec3& position, FixedVec3& velocity, bool jump) noexcept {
    // All callers use bounded positions. Do arithmetic in i64 before world clamping.
    if (jump && position.y == 0) { velocity.y = jump_per_tick; }
    if (position.y > 0 || velocity.y > 0) {
        velocity.y = clip_axis(static_cast<i64>(velocity.y) - gravity_per_tick,
                               -max_fall_per_tick, jump_per_tick);
    } else {
        velocity.y = 0;
    }
    const i64 nx = static_cast<i64>(position.x) + velocity.x;
    const i64 ny = static_cast<i64>(position.y) + velocity.y;
    const i64 nz = static_cast<i64>(position.z) + velocity.z;
    position = {clip_axis(nx, -world_bound, world_bound), clip_axis(ny, 0, world_bound),
                clip_axis(nz, -world_bound, world_bound)};
    if (nx != position.x) { velocity.x = 0; }
    if (ny <= 0 || ny > world_bound) { velocity.y = 0; }
    if (nz != position.z) { velocity.z = 0; }
}

// Exact rational slab test for the bounded simulation domain (no sqrt or tolerance).
// For valid bounded world coordinates and box extents, cross products fit in i64.
struct Fraction final { i64 numerator{}, denominator{1}; };
[[nodiscard]] constexpr bool fraction_less(Fraction a, Fraction b) noexcept {
    return a.numerator * b.denominator < b.numerator * a.denominator;
}
struct SweepHit final { bool hit{}; Fraction time{}; };

[[nodiscard]] inline SweepHit sweep_box(FixedVec3 from, FixedVec3 to, FixedVec3 center, i32 half) noexcept {
    if (!valid_position(from) || !valid_position(to) ||
        center.x < -world_bound || center.x > world_bound ||
        center.y < 0 || center.y > world_bound + 1024 ||
        center.z < -world_bound || center.z > world_bound ||
        half < 0 || half > 4096) { return {}; }
    Fraction enter{0, 1};
    Fraction exit{1, 1};
    const auto slab = [&](i32 a, i32 b, i32 c) {
        const i64 delta = static_cast<i64>(b) - a;
        const i64 min = static_cast<i64>(c) - half;
        const i64 max = static_cast<i64>(c) + half;
        if (delta == 0) { return a >= min && a <= max; }
        Fraction first{}, last{};
        if (delta > 0) {
            first = {min - a, delta};
            last = {max - a, delta};
        } else {
            first = {a - max, -delta};
            last = {a - min, -delta};
        }
        if (fraction_less(enter, first)) { enter = first; }
        if (fraction_less(last, exit)) { exit = last; }
        return !fraction_less(exit, enter);
    };
    if (!slab(from.x, to.x, center.x) || !slab(from.y, to.y, center.y) ||
        !slab(from.z, to.z, center.z)) { return {}; }
    return {true, enter};
}

} // namespace kritika::combat
