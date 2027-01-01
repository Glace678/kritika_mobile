#pragma once
#include "core/contracts/i_platform_mem.hpp"
namespace kritika {
struct AudioFormat final { u32 sample_rate{48000}; u16 channels{2}; };
struct VoiceHandle final { u64 value{}; explicit constexpr operator bool() const noexcept { return value!=0; } };
struct PcmView final { AudioFormat format{}; std::span<const float> interleaved{}; };
struct VoiceParams final { Vec3 position{}; float gain{1.0f}; bool loop{}; };
struct VideoFrameView final { u64 timestamp_ns{}; u32 width{},height{},stride_bytes{}; std::span<const std::byte> rgba{}; };
// Producer owns input until submit returns; implementations copy or explicitly hold
// caller-managed leases. Render fills a caller-owned interleaved buffer.
class IAudioMixer {
public:
    virtual ~IAudioMixer() = default;
    [[nodiscard]] virtual Result<VoiceHandle> submit(PcmView, VoiceParams) noexcept = 0;
    virtual Status stop(VoiceHandle) noexcept = 0;
    virtual Status render(std::span<float> interleaved) noexcept = 0;
};
static_assert(sizeof(VoiceHandle)==8);
} // namespace kritika
