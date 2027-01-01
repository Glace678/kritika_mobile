#pragma once

// Original-engine v1.0 contract; versioned source-level boundary, not a cross-compiler ABI.
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <type_traits>

namespace kritika {

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using u64 = std::uint64_t;
using i32 = std::int32_t;
using i64 = std::int64_t;

inline constexpr u32 contract_version_major = 1;
inline constexpr u32 contract_version_minor = 0;
struct Vec2 final { float x{}, y{}; };
struct Vec3 final { float x{}, y{}, z{}; };
static_assert(sizeof(Vec3) == 3 * sizeof(float));

enum class Error : u8 {
    ok = 0,
    invalid_argument,
    insufficient_capacity,
    invalid_handle,
    not_found,
    io_error,
    unavailable,
    invalid_state,
    unsupported,
    would_block,
    spec_pending,
};

struct Status final {
    Error error{Error::ok};
    [[nodiscard]] constexpr explicit operator bool() const noexcept { return error == Error::ok; }
};

template <typename T>
struct Result final {
    T value{};
    Error error{Error::ok};
    [[nodiscard]] constexpr explicit operator bool() const noexcept { return error == Error::ok; }
};

[[nodiscard]] constexpr bool is_power_of_two(std::size_t value) noexcept {
    return value != 0 && (value & (value - 1)) == 0;
}

// Output stays unchanged on failure. Restrict inputs to unsigned sizes.
[[nodiscard]] constexpr bool checked_add(std::size_t a, std::size_t b, std::size_t& output) noexcept {
    if (b > std::numeric_limits<std::size_t>::max() - a) {
        return false;
    }
    output = a + b;
    return true;
}

[[nodiscard]] constexpr bool checked_multiply(std::size_t a, std::size_t b, std::size_t& output) noexcept {
    if (a != 0 && b > std::numeric_limits<std::size_t>::max() / a) {
        return false;
    }
    output = a * b;
    return true;
}

[[nodiscard]] constexpr bool checked_align_up(std::size_t value, std::size_t alignment,
                                                std::size_t& output) noexcept {
    if (!is_power_of_two(alignment)) {
        return false;
    }
    const auto padding = (alignment - (value & (alignment - 1))) & (alignment - 1);
    return checked_add(value, padding, output);
}

// A non-owning, single-threaded allocation lifetime. No implicit construction or destruction
// of objects is performed; reset invalidates all previously returned leases.
class IFrameAllocator {
public:
    virtual ~IFrameAllocator() = default;
    [[nodiscard]] virtual Result<std::span<std::byte>> allocate(
        std::size_t bytes, std::size_t alignment) noexcept = 0;
    virtual void reset() noexcept = 0;
    [[nodiscard]] virtual std::size_t used() const noexcept = 0;
    [[nodiscard]] virtual std::size_t capacity() const noexcept = 0;
};

static_assert(sizeof(u8) == 1 && sizeof(u16) == 2 && sizeof(u32) == 4 && sizeof(u64) == 8);
static_assert(std::is_trivially_copyable_v<Status>);
static_assert(sizeof(Error) == sizeof(u8));

}  // namespace kritika
