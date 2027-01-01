#include "core/base/frame_arena.hpp"
#include "core/contracts/i_rhi_gfx.hpp"
#include "core/contracts/i_vfs_data.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>

namespace {

std::size_t checks = 0;
std::size_t failures = 0;

#define CHECK(expression) do { \
    ++checks; \
    if (!(expression)) { \
        ++failures; \
        std::fprintf(stderr, "line %d: %s failed\n", __LINE__, #expression); \
    } \
} while (false)

void test_checked_arithmetic() {
    using namespace kritika;
    const auto max = std::numeric_limits<std::size_t>::max();
    std::size_t out = 999;
    CHECK(checked_add(0, 0, out) && out == 0);
    CHECK(checked_add(max - 1, 1, out) && out == max);
    CHECK(!checked_add(max, 1, out) && out == max);
    CHECK(checked_multiply(0, max, out) && out == 0);
    CHECK(checked_multiply(max, 1, out) && out == max);
    CHECK(!checked_multiply(max, 2, out) && out == max);
    CHECK(checked_multiply(19, 21, out) && out == 399);
    CHECK(checked_align_up(0, 1, out) && out == 0);
    CHECK(checked_align_up(1, 16, out) && out == 16);
    CHECK(checked_align_up(16, 16, out) && out == 16);
    CHECK(checked_align_up(max - 15, 16, out) && out == max - 15);
    CHECK(!checked_align_up(max, 16, out) && out == max - 15);
    CHECK(!checked_align_up(1, 0, out) && out == max - 15);
    CHECK(!checked_align_up(1, 3, out) && out == max - 15);
    CHECK(!is_power_of_two(0) && is_power_of_two(1) && is_power_of_two(1024) && !is_power_of_two(3));
}

void test_empty_and_invalid() {
    using namespace kritika;
    FrameArena empty(std::span<std::byte>{});
    CHECK(empty.capacity() == 0 && empty.used() == 0);
    CHECK(empty.allocate(1, 1).error == Error::insufficient_capacity);
    CHECK(empty.allocate(0, 1).error == Error::invalid_argument);
    CHECK(empty.allocate(1, 0).error == Error::invalid_argument);
    CHECK(empty.allocate(1, 7).error == Error::invalid_argument);
    CHECK(empty.used() == 0);
    empty.reset();
    CHECK(empty.remaining() == 0);
}

void test_sequential_and_reset() {
    using namespace kritika;
    alignas(64) std::array<std::byte, 256> memory{};
    auto storage = std::span<std::byte>{memory}.subspan(1);
    FrameArena arena(storage);
    const auto a = arena.allocate(23, 16);
    CHECK(a && a.value.size() == 23);
    if (!a) { return; }
    CHECK(reinterpret_cast<std::uintptr_t>(a.value.data()) % 16 == 0);
    CHECK(arena.used() == 15 + 23);
    std::ranges::fill(a.value, std::byte{0x5a});
    const auto b = arena.allocate(59, 32);
    CHECK(b && b.value.size() == 59);
    if (!b) { return; }
    CHECK(reinterpret_cast<std::uintptr_t>(b.value.data()) % 32 == 0);
    CHECK(a.value.data() + a.value.size() <= b.value.data());
    std::ranges::fill(b.value, std::byte{0xa5});
    CHECK(std::ranges::all_of(a.value, [](std::byte byte) { return byte == std::byte{0x5a}; }));
    const auto before = arena.used();
    CHECK(arena.allocate(std::numeric_limits<std::size_t>::max(), 1).error == Error::insufficient_capacity);
    CHECK(arena.used() == before);
    CHECK(arena.allocate(1, 3).error == Error::invalid_argument);
    CHECK(arena.used() == before);
    const auto tail = arena.allocate(arena.remaining(), 1);
    CHECK(tail && arena.remaining() == 0);
    CHECK(arena.allocate(1, 1).error == Error::insufficient_capacity);
    CHECK(arena.used() == arena.capacity());
    arena.reset();
    CHECK(arena.used() == 0 && arena.remaining() == arena.capacity());
    const auto after = arena.allocate(23, 16);
    CHECK(after && after.value.data() == a.value.data());
}

void test_alignment_and_capacity_exhaustively() {
    using namespace kritika;
    alignas(128) std::array<std::byte, 256> memory{};
    // All backing offsets, several alignments, and allocations straddling exact capacity.
    for (std::size_t offset = 0; offset < 64; ++offset) {
        for (std::size_t alignment = 1; alignment <= 128; alignment *= 2) {
            for (std::size_t prefix = 0; prefix < 4; ++prefix) {
                for (const std::size_t request : {std::size_t{1}, std::size_t{31}, std::size_t{64},
                                                  std::size_t{127}, std::size_t{128}, std::size_t{129}}) {
                    auto span = std::span<std::byte>{memory}.subspan(offset, 128);
                    FrameArena arena(span);
                    if (prefix != 0) {
                        CHECK(arena.allocate(prefix, 1));
                    }
                    const auto used_before = arena.used();
                    const auto expected_padding =
                        (alignment - ((offset + prefix) % alignment)) % alignment;
                    const auto actual = arena.allocate(request, alignment);
                    if (request <= 128 - prefix && expected_padding <= 128 - prefix - request) {
                        CHECK(actual);
                        if (actual) {
                            CHECK(actual.value.data() == span.data() + prefix + expected_padding);
                            CHECK(actual.value.size() == request);
                            CHECK(arena.used() == prefix + expected_padding + request);
                        }
                    } else {
                        CHECK(!actual && actual.error == Error::insufficient_capacity);
                        CHECK(actual.value.empty());
                        CHECK(arena.used() == used_before);
                    }
                }
            }
        }
    }
}

void test_draft_header_invariants() {
    using namespace kritika;
    CHECK(!(FileHandle{}));
    CHECK((FileHandle{42}));
    CHECK(!(FrameToken{}));
    CHECK((FrameToken{7}));
    CHECK(!(Extent2D{1, 0}).valid());
    CHECK((Extent2D{1280, 720}).valid());
    CHECK(Status{Error::ok});
    CHECK(!Status{Error::unavailable});
}

}  // namespace

int main() {
    test_checked_arithmetic();
    test_empty_and_invalid();
    test_sequential_and_reset();
    test_alignment_and_capacity_exhaustively();
    test_draft_header_invariants();
    std::printf("foundation_frame_arena: %zu checks, %zu failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
