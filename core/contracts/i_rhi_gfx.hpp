#pragma once

// Original-engine v1.0 contract. No graphics backend, shaders, assets or gameplay.
#include "core/contracts/i_platform_mem.hpp"

namespace kritika {

struct Extent2D final {
    u32 width{0};
    u32 height{0};
    [[nodiscard]] constexpr bool valid() const noexcept { return width != 0 && height != 0; }
};

struct FrameToken final {
    u64 value{0};
    [[nodiscard]] constexpr explicit operator bool() const noexcept { return value != 0; }
};

enum class RenderDeviceState : u8 { unavailable = 0, idle, recording, lost };

// A backend owns native resources. Successful begin_frame returns a single-use nonzero
// token. The caller must pair it with end_frame or cancel_frame before a new frame begins.
// Callers serialize lifecycle methods; backend synchronization is implementation-defined.
class IRenderDevice {
public:
    virtual ~IRenderDevice() = default;
    [[nodiscard]] virtual RenderDeviceState state() const noexcept = 0;
    [[nodiscard]] virtual Result<FrameToken> begin_frame(Extent2D extent) noexcept = 0;
    [[nodiscard]] virtual Status end_frame(FrameToken token) noexcept = 0;
    virtual void cancel_frame(FrameToken token) noexcept = 0;
};

static_assert(sizeof(Extent2D) == 2 * sizeof(u32));
static_assert(sizeof(FrameToken) == sizeof(u64));
static_assert(std::is_trivially_copyable_v<Extent2D>);

}  // namespace kritika
