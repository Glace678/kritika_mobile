#pragma once
#include "core/contracts/i_audio_video.hpp"
#include <array>
#include <limits>
#include <iosfwd>
namespace kritika::audio {
// Bounded single-owner 48 kHz stereo mixer. Queue mutations to the audio
// owner (or stop callback). Render never allocates.
class Mixer final : public IAudioMixer {
public:
    static constexpr std::size_t max_voices=8;
    static constexpr std::size_t max_samples=32768;
    Result<VoiceHandle> submit(PcmView, VoiceParams) noexcept override;
    Status stop(VoiceHandle) noexcept override;
    Status render(std::span<float>) noexcept override;
    [[nodiscard]] std::size_t active_voices() const noexcept;
private:
    struct Voice {
        std::array<float,max_samples> pcm{};
        std::size_t length{}, cursor{};
        u32 generation{};
        u16 channels{};
        bool active{}, loop{};
        float left{}, right{};
    };
    std::array<Voice,max_voices> voices_{};
};
[[nodiscard]] bool write_wav(std::ostream&, std::span<const float> interleaved) noexcept;
enum class Backend : u8 { headless, aaudio_available, opensl_available };
[[nodiscard]] Backend probe_backend() noexcept;
} // namespace kritika::audio
