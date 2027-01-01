// Deliberately outside production targets; only an explicit offline-fixture build may enable it.
#ifndef KRITIKA_OFFLINE_SIM_HARNESS
#error "Offline fixture executable requires explicit KRITIKA_OFFLINE_SIM_HARNESS=1"
#endif
#if KRITIKA_OFFLINE_SIM_HARNESS != 1
#error "Invalid offline fixture build setting"
#endif

#include "core/world/authority_mirror.hpp"

#include <array>
#include <charconv>
#include <cstdio>
#include <string_view>

int main(int argc, char** argv) {
    using namespace kritika;
    namespace c = combat;
    namespace w = world;
    u64 ticks = 36000; // 600 s of fixed simulation time, no wall-clock sleep.
    if (argc == 3 && std::string_view(argv[1]) == "--ticks") {
        const std::string_view arg(argv[2]);
        const auto parsed = std::from_chars(arg.data(), arg.data() + arg.size(), ticks);
        if (parsed.ec != std::errc{} || parsed.ptr != arg.data() + arg.size() || ticks == 0 || ticks > 1000000) {
            std::fputs("invalid tick count\n", stderr); return 2;
        }
    } else if (argc != 1) {
        std::fputs("usage: offline_sim [--ticks N]\n", stderr); return 2;
    }

    // Isolated synthetic fixtures. No IO endpoint, login credentials or save namespace.
    w::FixedStepWorld local;
    w::AuthorityMirror presentation;
    const auto a = local.spawn_actor({-2 * c::units_per_meter, 0, 0});
    const auto b = local.spawn_actor({2 * c::units_per_meter, 0, 0});
    if (!a || !b || !presentation.apply(local.snapshot())) { return 1; }
    u64 hit_count = 0;
    for (u64 t = 1; t <= ticks; ++t) {
        const auto phase = t % 160U;
        const float direction = phase < 80U ? 1.0F : -1.0F;
        const u32 buttons_a = t % 29U == 0 ? c::launch_button : (t % 47U == 0 ? c::jump_button : 0U);
        const u32 buttons_b = t % 31U == 0 ? c::act_button : 0U;
        const std::array<InputIntent, 2> intents{{{a.value, t, {direction, 0.0F}, buttons_a},
                                                 {b.value, t, {-direction, 0.0F}, buttons_b}}};
        for (const auto& i : intents) { if (!presentation.queue_intent(i)) { return 1; } }
        if (!local.step(presentation.pending_intents()) || !presentation.apply(local.snapshot()) ||
            !presentation.pending_intents().empty()) { return 1; }
        hit_count += local.hits().size();
    }
    std::printf("ENV=OFFLINE_SIM account=mock_fixture tick_rate=60 ticks=%llu hit_count=%llu digest=%016llx\n",
                static_cast<unsigned long long>(ticks), static_cast<unsigned long long>(hit_count),
                static_cast<unsigned long long>(local.deterministic_digest()));
    return 0;
}
