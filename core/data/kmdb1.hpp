#pragma once
#include "core/contracts/i_platform_mem.hpp"

namespace kritika::data {
// Original generic binary record format, not an imported game's database.
// Canonical 32-byte header, 24-byte sorted index records, contiguous payloads.
// All integers little-endian; IEEE CRC32 detects corruption, not authenticity.
inline constexpr std::size_t kmdb_header_size = 32;
inline constexpr std::size_t kmdb_entry_size = 24;
inline constexpr std::size_t kmdb_max_entries = 65536;
inline constexpr std::size_t kmdb_max_bytes = 64 * 1024 * 1024;
struct RecordKey {
    u32 schema{};
    u32 record{};
    friend constexpr bool operator==(RecordKey, RecordKey) noexcept = default;
    friend constexpr bool operator<(RecordKey a, RecordKey b) noexcept {
        return a.schema < b.schema || (a.schema == b.schema && a.record < b.record);
    }
};
struct RecordInput { RecordKey key{}; std::span<const std::byte> payload{}; };
[[nodiscard]] u32 crc32(std::span<const std::byte> input) noexcept;
[[nodiscard]] Result<std::size_t> encoded_size(std::span<const RecordInput> inputs) noexcept;
// Inputs must have strictly ascending keys, nonzero schema and record IDs.
// Output must not alias inputs or their payloads. Failure leaves output unchanged.
[[nodiscard]] Result<std::size_t> encode_kmdb1(std::span<const RecordInput> inputs,
                                               std::span<std::byte> output) noexcept;
class KmdbView {
public:
    // Successful view borrows immutable backing bytes until reset or caller invalidation.
    // Failed open preserves the previous view.
    [[nodiscard]] Status open(std::span<const std::byte> input) noexcept;
    void reset() noexcept { bytes_ = {}; count_ = 0; data_offset_ = 0; }
    [[nodiscard]] bool valid() const noexcept { return !bytes_.empty(); }
    [[nodiscard]] std::size_t record_count() const noexcept { return count_; }
    [[nodiscard]] Result<std::span<const std::byte>> lookup(RecordKey key) const noexcept;
private:
    std::span<const std::byte> bytes_{};
    std::size_t count_{};
    std::size_t data_offset_{};
};
} // namespace kritika::data
