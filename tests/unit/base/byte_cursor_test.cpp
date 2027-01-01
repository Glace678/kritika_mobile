#include "core/base/byte_cursor.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <span>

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

constexpr std::byte sentinel{0xcc};

void test_known_endian_and_unaligned() {
    using namespace kritika;
    alignas(8) std::array<std::byte, 17> storage{};
    storage.fill(sentinel);
    ByteWriter writer(std::span<std::byte>{storage}.subspan(1, 15));
    CHECK(writer.position() == 0 && writer.remaining() == 15);
    CHECK(writer.write_u8(0x99));
    CHECK(writer.write_u16(0x1357));
    CHECK(writer.write_u32(0x89abcdefU));
    CHECK(writer.write_u64(0x0123456789abcdefULL));
    CHECK(writer.position() == 15 && writer.remaining() == 0);
    constexpr std::array<std::byte, 15> expected{
        std::byte{0x99}, std::byte{0x57}, std::byte{0x13}, std::byte{0xef},
        std::byte{0xcd}, std::byte{0xab}, std::byte{0x89}, std::byte{0xef},
        std::byte{0xcd}, std::byte{0xab}, std::byte{0x89}, std::byte{0x67},
        std::byte{0x45}, std::byte{0x23}, std::byte{0x01},
    };
    CHECK(std::ranges::equal(writer.written_view(), expected));
    CHECK(storage.front() == sentinel && storage.back() == sentinel);
    ByteReader reader(writer.written_view());
    std::uint8_t v8 = 0;
    std::uint16_t v16 = 0;
    std::uint32_t v32 = 0;
    std::uint64_t v64 = 0;
    CHECK(reader.read_u8(v8) && v8 == 0x99);
    CHECK(reader.read_u16(v16) && v16 == 0x1357);
    CHECK(reader.read_u32(v32) && v32 == 0x89abcdefU);
    CHECK(reader.read_u64(v64) && v64 == 0x0123456789abcdefULL);
    CHECK(reader.position() == 15 && reader.remaining() == 0 && reader.remaining_view().empty());
}

template <typename UInt, typename Read, typename Write>
void test_primitive_atomic(Read read, Write write, UInt value) {
    using namespace kritika;
    for (std::size_t start = 0; start < 8; ++start) {
        for (std::size_t cap = 0; cap <= sizeof(UInt) + 1; ++cap) {
            // Every starting address modulo 8, with every short capacity and exact/extra fits.
            alignas(8) std::array<std::byte, 24> storage{};
            storage.fill(sentinel);
            const auto original = storage;
            ByteWriter writer(std::span<std::byte>{storage}.subspan(start, cap));
            if (cap < sizeof(UInt)) {
                CHECK(!(writer.*write)(value));
                CHECK(writer.position() == 0 && writer.remaining() == cap);
                CHECK(storage == original);
            } else {
                CHECK((writer.*write)(value));
                CHECK(writer.position() == sizeof(UInt) && writer.remaining() == cap - sizeof(UInt));
                CHECK(std::ranges::all_of(std::span<const std::byte>{storage}.first(start),
                                           [](std::byte b) { return b == sentinel; }));
                CHECK(std::ranges::all_of(std::span<const std::byte>{storage}.subspan(start + sizeof(UInt)),
                                           [](std::byte b) { return b == sentinel; }));
            }
            ByteReader reader(std::span<const std::byte>{storage}.subspan(start, cap));
            UInt out = 0;
            if (cap < sizeof(UInt)) {
                out = std::numeric_limits<UInt>::max();
                CHECK(!(reader.*read)(out));
                CHECK(out == std::numeric_limits<UInt>::max());
                CHECK(reader.position() == 0 && reader.remaining() == cap);
            } else {
                CHECK((reader.*read)(out));
                CHECK(out == value);
                CHECK(reader.position() == sizeof(UInt) && reader.remaining() == cap - sizeof(UInt));
            }
        }
    }
}

void test_all_primitive_widths() {
    using namespace kritika;
    test_primitive_atomic<std::uint8_t>(&ByteReader::read_u8, &ByteWriter::write_u8, 0xa5);
    test_primitive_atomic<std::uint16_t>(&ByteReader::read_u16, &ByteWriter::write_u16, 0x1234);
    test_primitive_atomic<std::uint32_t>(&ByteReader::read_u32, &ByteWriter::write_u32, 0xFA112233U);
    test_primitive_atomic<std::uint64_t>(&ByteReader::read_u64, &ByteWriter::write_u64, 0xAC01020304050607ULL);
}

void test_failure_after_partial_progress() {
    using namespace kritika;
    std::array<std::byte, 5> buffer{};
    buffer.fill(sentinel);
    ByteWriter writer(buffer);
    CHECK(writer.write_u32(0x78563412));
    const auto old = buffer;
    CHECK(!writer.write_u16(0xffff));
    CHECK(writer.position() == 4 && writer.remaining() == 1 && buffer == old);
    CHECK(!writer.write_u32(0));
    CHECK(!writer.write_u64(0));
    CHECK(writer.position() == 4 && buffer == old);
    CHECK(writer.write_u8(0x99));
    CHECK(!writer.write_u8(0xff));
    CHECK(writer.position() == 5 && buffer[4] == std::byte{0x99});
    ByteReader reader(buffer);
    CHECK(reader.skip(4));
    const auto huge = std::numeric_limits<std::size_t>::max();
    CHECK(!reader.skip(huge));
    std::uint16_t x16 = 0x55aa;
    std::uint32_t x32 = 0x55aa55aaU;
    std::uint64_t x64 = 0x55aa55aa55aa55aaULL;
    CHECK(!reader.read_u16(x16) && x16 == 0x55aa);
    CHECK(!reader.read_u32(x32) && x32 == 0x55aa55aaU);
    CHECK(!reader.read_u64(x64) && x64 == 0x55aa55aa55aa55aaULL);
    CHECK(reader.position() == 4 && reader.remaining() == 1);
    std::uint8_t x = 0;
    CHECK(reader.read_u8(x) && x == 0x99);
    CHECK(!reader.read_u8(x) && x == 0x99 && reader.position() == 5);
}

void test_bytes_and_views() {
    using namespace kritika;
    constexpr std::array<std::byte, 4> input{
        std::byte{0x00}, std::byte{0xff}, std::byte{0x11}, std::byte{0x80}};
    std::array<std::byte, 6> output{};
    output.fill(sentinel);
    ByteWriter writer(output);
    CHECK(writer.write_u8(0xfa));
    CHECK(writer.write_bytes(input));
    const auto before = output;
    CHECK(!writer.write_bytes(input));
    CHECK(writer.position() == 5 && before == output);
    CHECK(writer.write_bytes(std::span<const std::byte>{}));
    CHECK(writer.position() == 5);
    CHECK(writer.write_u8(0xce));
    CHECK(std::ranges::equal(std::span<const std::byte>{output}.subspan(1, 4), input));
    ByteReader reader(output);
    CHECK(reader.skip(1));
    std::array<std::byte, 7> target{};
    target.fill(sentinel);
    const auto untouched = target;
    CHECK(!reader.read_bytes(target));
    CHECK(target == untouched && reader.position() == 1);
    std::span<const std::byte> view = input;
    CHECK(!reader.read_view(std::numeric_limits<std::size_t>::max(), view));
    CHECK(view.data() == input.data() && view.size() == input.size() && reader.position() == 1);
    CHECK(reader.read_view(2, view));
    CHECK(view.data() == output.data() + 1 && view.size() == 2);
    CHECK(std::ranges::equal(view, std::span<const std::byte>{input}.first(2)));
    CHECK(reader.read_bytes(std::span<std::byte>{target}.subspan(2, 2)));
    CHECK(target[2] == input[2] && target[3] == input[3]);
    CHECK(target[1] == sentinel && target[4] == sentinel);
    CHECK(reader.position() == 5 && reader.remaining() == 1);
    CHECK(reader.read_view(0, view) && view.empty() && reader.position() == 5);
    CHECK(reader.read_bytes(std::span<std::byte>{}) && reader.position() == 5);
    CHECK(reader.read_view(1, view) && view.size() == 1 && view[0] == std::byte{0xce});
}

void test_empty_and_overlapping() {
    using namespace kritika;
    ByteReader empty_reader(std::span<const std::byte>{});
    ByteWriter empty_writer(std::span<std::byte>{});
    std::span<const std::byte> view;
    std::uint8_t value = 7;
    CHECK(empty_reader.read_bytes(std::span<std::byte>{}));
    CHECK(empty_reader.read_view(0, view) && view.empty());
    CHECK(!empty_reader.read_u8(value) && value == 7);
    CHECK(!empty_reader.read_view(1, view) && view.empty());
    CHECK(empty_writer.write_bytes(std::span<const std::byte>{}));
    CHECK(!empty_writer.write_u8(0));
    CHECK(empty_reader.position() == 0 && empty_writer.position() == 0);
    std::array<std::byte, 6> buffer{
        std::byte{1}, std::byte{2}, std::byte{3}, std::byte{4}, std::byte{5}, std::byte{6}};
    const auto source = std::span<std::byte>{buffer};
    ByteWriter writer(source.subspan(1));
    CHECK(writer.write_bytes(source.first(4)));
    constexpr std::array<std::byte, 6> after_writer{
        std::byte{1}, std::byte{1}, std::byte{2}, std::byte{3}, std::byte{4}, std::byte{6}};
    CHECK(buffer == after_writer);
    ByteReader reader(source.subspan(1, 4));
    CHECK(reader.read_bytes(source.first(4)));
    constexpr std::array<std::byte, 6> after_reader{
        std::byte{1}, std::byte{2}, std::byte{3}, std::byte{4}, std::byte{4}, std::byte{6}};
    CHECK(buffer == after_reader);
}

void test_roundtrip_values() {
    using namespace kritika;
    // Deterministic coverage of full-width bit patterns without any alignment assumptions.
    std::uint64_t current = 0x086aafde32401fabULL;
    for (int i = 0; i < 4096; ++i) {
        current ^= current << 13U;
        current ^= current >> 7U;
        current ^= current << 17U;
        std::array<std::byte, 9> memory{};
        ByteWriter writer(std::span<std::byte>{memory}.subspan(1));
        CHECK(writer.write_u64(current));
        ByteReader reader(writer.written_view());
        std::uint64_t decoded = 0;
        CHECK(reader.read_u64(decoded) && decoded == current);
    }
}

} // namespace

int main() {
    test_known_endian_and_unaligned();
    test_all_primitive_widths();
    test_failure_after_partial_progress();
    test_bytes_and_views();
    test_empty_and_overlapping();
    test_roundtrip_values();
    std::printf("byte_cursor: %zu checks, %zu failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
