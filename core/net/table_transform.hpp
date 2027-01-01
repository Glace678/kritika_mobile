#pragma once
#include "core/contracts/i_platform_mem.hpp"

namespace kritika::net {
// User-owned SboxCryptor.java interop arithmetic. Caller supplies an approved
// direction-specific 256 x 256 table and initial counter. No table resources,
// session keys or handshake assumptions are bundled. NOT a security cipher.
inline constexpr std::size_t transform_table_size = 65536;
class TableTransform {
public:
    explicit TableTransform(std::span<const std::byte, transform_table_size> table,
                            u32 initial_counter) noexcept
        : table_(table), initial_(initial_counter), counter_(initial_counter) {}
    // Table storage is borrowed immutable and must outlive this connection.
    // Transform exclusively owned bytes; connection state is single-threaded.
    void apply(std::span<std::byte> data) noexcept;
    [[nodiscard]] Status apply_at(std::span<std::byte> data, std::size_t offset, std::size_t length) noexcept;
    [[nodiscard]] u32 counter() const noexcept { return counter_; }
    void reset() noexcept { counter_ = initial_; }
    [[nodiscard]] static u8 row(u32 counter) noexcept;
private:
    std::span<const std::byte, transform_table_size> table_;
    u32 initial_{};
    u32 counter_{};
};
} // namespace kritika::net
