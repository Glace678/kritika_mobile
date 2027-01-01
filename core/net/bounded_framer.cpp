#include "core/net/bounded_framer.hpp"
#include "core/base/byte_cursor.hpp"
#include <algorithm>
#include <cstring>
#include <stdexcept>

namespace kritika::net {
bool recognized_profile(u16 value) noexcept {
    return std::find(user_stream_profiles.begin(), user_stream_profiles.end(), value) != user_stream_profiles.end();
}
FrameProbe probe_frame(std::span<const std::byte> input, std::size_t max_frame) noexcept {
    if (input.size() < wire_header_size) return {};
    ByteReader reader(input.first(wire_clear_prefix));
    WirePrefix prefix{};
    if (!reader.read_u16(prefix.total_length) || !reader.read_u16(prefix.stream_profile)) return {};
    if (prefix.total_length < wire_header_size) return {FramePhase::rejected, FrameReject::undersized, prefix};
    if (prefix.total_length > max_frame) return {FramePhase::rejected, FrameReject::oversized, prefix};
    if (!recognized_profile(prefix.stream_profile)) return {FramePhase::rejected, FrameReject::unknown_profile, prefix};
    return {input.size() < prefix.total_length ? FramePhase::need_body : FramePhase::ready,
            FrameReject::none, prefix};
}
Result<std::size_t> assemble_clear_frame(u16 profile, u16 opcode, std::span<const std::byte> payload,
                                        std::span<std::byte> output) noexcept {
    if (!recognized_profile(profile) || payload.size() > wire_max_frame - wire_header_size) {
        return {0, Error::invalid_argument};
    }
    const auto length = wire_header_size + payload.size();
    if (output.size() < length) return {0, Error::insufficient_capacity};
    // Move body before writing prefix to tolerate caller-owned overlapping spans.
    if (!payload.empty()) std::memmove(output.data() + wire_header_size, payload.data(), payload.size());
    ByteWriter out(output.first(wire_header_size));
    if (!out.write_u16(static_cast<u16>(length)) || !out.write_u16(profile) || !out.write_u16(opcode)) {
        return {0, Error::invalid_state}; // unreachable after bounds preflight
    }
    return {length, Error::ok};
}
FrameAccumulator::FrameAccumulator(std::size_t limit) {
    if (limit < wire_header_size || limit > wire_max_frame) throw std::invalid_argument("wire frame capacity");
    storage_.resize(limit);
}
FeedResult FrameAccumulator::append(std::span<const std::byte> input) noexcept {
    std::size_t consumed = 0;
    if (state_.phase == FramePhase::rejected || state_.phase == FramePhase::ready) return {0, state_};
    if (filled_ < wire_header_size) {
        const auto amount = std::min(wire_header_size - filled_, input.size());
        if (amount != 0) std::memcpy(storage_.data() + filled_, input.data(), amount);
        filled_ += amount;
        consumed += amount;
        if (filled_ < wire_header_size) return {consumed, state_};
        state_ = probe_frame(std::span<const std::byte>(storage_).first(filled_), storage_.size());
    }
    if (state_.phase == FramePhase::need_body) {
        const auto amount = std::min(static_cast<std::size_t>(state_.prefix.total_length) - filled_, input.size() - consumed);
        if (amount != 0) std::memcpy(storage_.data() + filled_, input.data() + consumed, amount);
        filled_ += amount;
        consumed += amount;
        if (filled_ == state_.prefix.total_length) state_.phase = FramePhase::ready;
    }
    return {consumed, state_};
}
std::span<const std::byte> FrameAccumulator::current() const noexcept {
    return state_.phase == FramePhase::ready ? std::span<const std::byte>(storage_).first(filled_) : std::span<const std::byte>{};
}
bool FrameAccumulator::consume() noexcept {
    if (state_.phase != FramePhase::ready) return false;
    reset_new_session();
    return true;
}
void FrameAccumulator::reset_new_session() noexcept { filled_ = 0; state_ = {}; }
} // namespace kritika::net
