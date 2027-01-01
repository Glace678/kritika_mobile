#include "core/combat/fixed_motion.hpp"

#include <array>
#include <cmath>
#include <cstdio>
#include <limits>

namespace {
std::size_t checks{}, failures{};
#define CHECK(...) do { ++checks; if (!(__VA_ARGS__)) { ++failures; std::fprintf(stderr, "line %d failed: %s\n", __LINE__, #__VA_ARGS__); } } while(false)

void test_motion() {
    using namespace kritika;
    using namespace kritika::combat;
    CHECK(quantized_move({1, 1}).x == walk_per_tick / 2);
    CHECK(quantized_move({1, 1}).z == walk_per_tick / 2);
    CHECK(quantized_move({-1, 0}).x == -walk_per_tick);
    CHECK(quantized_move({std::numeric_limits<float>::infinity(), 0}).x == 0);
    CHECK(quantized_move({std::numeric_limits<float>::quiet_NaN(), 1}).z == 0);
    CHECK(!valid_intent({1, 1, {0, 0}, act_button | launch_button}));
    CHECK(!valid_intent({1, 1, {0, 0}, 0x80000000U}));
    CHECK(!valid_intent({1, 1, {2, 0}, 0}));
    CHECK(valid_intent({1, 1, {-1, 1}, jump_button}));
    FixedVec3 p{}, v{};
    integrate_body(p, v, true);
    CHECK(p.y > 0 && v.y > 0);
    i32 peak = 0;
    for (int i = 0; i < 120; ++i) {
        integrate_body(p, v, false);
        peak = std::max(peak, p.y);
        CHECK(valid_position(p));
    }
    CHECK(peak > jump_per_tick && p.y == 0 && v.y == 0);
    p = {world_bound - 1, 0, -world_bound + 1};
    v = {walk_per_tick, 0, -walk_per_tick};
    integrate_body(p, v, false);
    CHECK(p.x == world_bound && p.z == -world_bound && v.x == 0 && v.z == 0);
    p = {0, world_bound - 1, 0}; v = {0, jump_per_tick, 0};
    integrate_body(p, v, false);
    CHECK(p.y == world_bound && v.y == 0);
}

void test_sweep() {
    using namespace kritika::combat;
    CHECK(sweep_box({0, 0, 0}, {1000, 0, 0}, {500, 0, 0}, 20).hit);
    CHECK(sweep_box({1000, 0, 0}, {0, 0, 0}, {500, 0, 0}, 20).hit);
    CHECK(!sweep_box({0, 0, 21}, {1000, 0, 21}, {500, 0, 0}, 20).hit);
    const auto exact = sweep_box({0, 0, 0}, {1000, 0, 0}, {500, 0, 0}, 20);
    CHECK(exact.time.numerator * 1000 == exact.time.denominator * 480);
    CHECK(sweep_box({0, 0, 0}, {0, 0, 0}, {0, 0, 0}, 0).hit);
    CHECK(!sweep_box({0, 0, 0}, {0, 0, 0}, {1, 0, 0}, 0).hit);
    CHECK(sweep_box({0, 0, 20}, {1000, 0, 20}, {500, 0, 0}, 20).hit); // inclusive tangent
    CHECK(!sweep_box({0, 0, 0}, {100, 0, 0}, {500, 0, 0}, 20).hit);
    CHECK(!sweep_box({500, 0, 0}, {1000, 0, 0}, {100, 0, 0}, 20).hit);
    const auto first = sweep_box({-world_bound, 0, 0}, {world_bound, 0, 0}, {-10, 0, 0}, 20);
    const auto second = sweep_box({-world_bound, 0, 0}, {world_bound, 0, 0}, {10, 0, 0}, 20);
    CHECK(first.hit && second.hit && fraction_less(first.time, second.time));
    CHECK(!sweep_box({0, 0, 0}, {0, 0, 0}, {0, 0, 0}, -1).hit);
    CHECK(!sweep_box({std::numeric_limits<int>::max(), 0, 0}, {0, 0, 0}, {0, 0, 0}, 20).hit);
}

} // namespace
int main() {
    test_motion();
    test_sweep();
    std::printf("fixed_motion: %zu checks, %zu failures\n", checks, failures);
    return failures ? 1 : 0;
}
