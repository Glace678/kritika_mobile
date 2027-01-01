#pragma once
#include "core/contracts/i_net_session.hpp"
#include <array>
#include <vector>

namespace kritika::net {
// Narrow adapter for the user's supplied FrameCodec.java header only. Bytes from
// offset 4 onward are opaque until the caller supplies an approved decryption path.
inline constexpr std::size_t wire_header_size = 6;
inline constexpr std::size_t wire_clear_prefix = 4;
inline constexpr std::size_t wire_max_frame = 65535;
inline constexpr std::array<u16, 3> user_stream_profiles{21984, 29662, 64682};

enum class FramePhase : u8 { need_header, need_body, ready, rejected };
enum class FrameReject : u8 { none, undersized, oversized, unknown_profile };
struct WirePrefix {
    u16 total_length{};
    u16 stream_profile{};
};
struct FrameProbe {
    FramePhase phase{FramePhase::need_header};
    FrameReject reject{FrameReject::none};
    WirePrefix prefix{};
};
struct FeedResult {
    std::size_t consumed{};
    FrameProbe probe{};
};
[[nodiscard]] bool recognized_profile(u16 value) noexcept;
[[nodiscard]] FrameProbe probe_frame(std::span<const std::byte> input,
                                     std::size_t max_frame = wire_max_frame) noexcept;
// Assemble a clear frame for an explicitly supplied user-owned adapter profile;
// no opcode dictionary or payload semantics are inferred. Caller owns output.
// Payload may overlap output (memmove). Output unchanged on precondition failure.
[[nodiscard]] Result<std::size_t> assemble_clear_frame(
    u16 stream_profile, u16 opcode, std::span<const std::byte> payload,
    std::span<std::byte> output) noexcept;

// One-frame bounded accumulator. Construction allocates once; append never allocates.
// A ready frame must be consumed before more bytes can be accepted. Rejected streams
// fail closed (no ciphertext resynchronization); reset is explicit for a new session.
class FrameAccumulator {
public:
    explicit FrameAccumulator(std::size_t limit = wire_max_frame);
    [[nodiscard]] FeedResult append(std::span<const std::byte> input) noexcept;
    [[nodiscard]] std::span<const std::byte> current() const noexcept;
    [[nodiscard]] FrameProbe status() const noexcept { return state_; }
    [[nodiscard]] bool consume() noexcept;
    void reset_new_session() noexcept;
    [[nodiscard]] std::size_t capacity() const noexcept { return storage_.size(); }
private:
    std::vector<std::byte> storage_;
    std::size_t filled_{};
    FrameProbe state_{};
};
} // namespace kritika::net
