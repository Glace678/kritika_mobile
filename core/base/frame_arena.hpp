#pragma once

#include "core/contracts/i_platform_mem.hpp"

namespace kritika {

// Caller owns the backing span and must keep it alive. Copy/move disabled to avoid aliasing
// the allocator cursor. Allocation and reset must be externally serialized.
class FrameArena final : public IFrameAllocator {
public:
    explicit FrameArena(std::span<std::byte> storage) noexcept : storage_(storage) {}
    FrameArena(const FrameArena&) = delete;
    FrameArena& operator=(const FrameArena&) = delete;
    FrameArena(FrameArena&&) = delete;
    FrameArena& operator=(FrameArena&&) = delete;

    [[nodiscard]] Result<std::span<std::byte>> allocate(
        std::size_t bytes, std::size_t alignment) noexcept override;
    void reset() noexcept override { used_ = 0; }
    [[nodiscard]] std::size_t used() const noexcept override { return used_; }
    [[nodiscard]] std::size_t capacity() const noexcept override { return storage_.size(); }
    [[nodiscard]] std::size_t remaining() const noexcept { return storage_.size() - used_; }

private:
    std::span<std::byte> storage_;
    std::size_t used_{0};
};

}  // namespace kritika
