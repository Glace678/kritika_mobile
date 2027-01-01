#pragma once
#include "core/contracts/i_rhi_gfx.hpp"
#include <array>
#include <memory>
#include <string_view>

namespace kritika::gfx {
struct Color final {float r{},g{},b{},a{1};};
struct Vertex final {Vec2 position{};Color color{};};
enum class Primitive:u8 {triangles,points};
struct GlesCapabilities final {
    int context_version{};
    std::string_view egl_vendor{}, gl_vendor{}, renderer{}, version{};
};
// Host-only EGL surfaceless pbuffer. Dynamic linkage allows the engine to
// report a missing runtime honestly. Android surface Vulkan etc. are separate.
class EglRenderDevice final:public IRenderDevice {
public:
    static constexpr std::size_t max_vertices=21'000;
    EglRenderDevice() noexcept;
    ~EglRenderDevice() override;
    EglRenderDevice(const EglRenderDevice&)=delete;
    EglRenderDevice& operator=(const EglRenderDevice&)=delete;
    [[nodiscard]] Status initialize(Extent2D extent) noexcept;
    void shutdown() noexcept;
    [[nodiscard]] GlesCapabilities capabilities() const noexcept;
    [[nodiscard]] std::string_view last_error() const noexcept;
    [[nodiscard]] RenderDeviceState state() const noexcept override {return state_;}
    [[nodiscard]] Result<FrameToken> begin_frame(Extent2D extent) noexcept override;
    [[nodiscard]] Status end_frame(FrameToken token) noexcept override;
    void cancel_frame(FrameToken token) noexcept override;
    [[nodiscard]] Status clear(FrameToken,Color) noexcept;
    [[nodiscard]] Status draw(FrameToken,Primitive,std::span<const Vertex>) noexcept;
    // RGBA8 from glReadPixels; first row is the pbuffer's bottom row.
    [[nodiscard]] Status read_rgba(FrameToken,std::span<u8>) noexcept;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    RenderDeviceState state_{RenderDeviceState::unavailable};
    Extent2D extent_{};
    u64 serial_{};
    FrameToken active_{};
    std::array<char,256> error_{};
    [[nodiscard]] bool valid_token(FrameToken t) const noexcept;
    [[nodiscard]] Status gpu_status(const char* operation) noexcept;
    void fail(const char*) noexcept;
};
} // namespace kritika::gfx
