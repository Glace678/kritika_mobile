#include "core/base/frame_arena.hpp"

#include <cstdint>
#include <limits>

namespace kritika {

Result<std::span<std::byte>> FrameArena::allocate(std::size_t bytes, std::size_t alignment) noexcept {
    // Pointer-address congruence uses uintptr_t, not alignment relative to offset zero.
    static_assert(std::numeric_limits<std::uintptr_t>::digits >=
                  std::numeric_limits<std::size_t>::digits);
    if (bytes == 0 || !is_power_of_two(alignment)) {
        return {{}, Error::invalid_argument};
    }
    const std::size_t available = remaining();
    if (bytes > available) {
        return {{}, Error::insufficient_capacity};
    }
    // bytes > 0 and bytes <= available guarantees that this is within the backing span.
    const auto address = reinterpret_cast<std::uintptr_t>(storage_.data() + used_);
    const auto mask = static_cast<std::uintptr_t>(alignment - 1);
    // Negation in unsigned arithmetic is modulo 2^N, so no undefined signed overflow.
    const auto padding = static_cast<std::size_t>((std::uintptr_t{0} - address) & mask);
    if (padding > available - bytes) {
        return {{}, Error::insufficient_capacity};
    }
    // The preceding inequality bounds both advances by the backing span.
    const std::size_t start = used_ + padding;
    const auto result = storage_.subspan(start, bytes);
    used_ = start + bytes;
    return {result, Error::ok};
}

}  // namespace kritika
