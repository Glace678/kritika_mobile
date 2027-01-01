#pragma once
#include "core/contracts/i_platform_mem.hpp"
namespace kritika {
using RequestId = u64;
enum class ConnectionState : u8 { disconnected, connecting, connected, authenticated, closing, failed };
struct MessageView final { RequestId local_request{}; std::span<const std::byte> bytes{}; };
struct TransportStatus final { ConnectionState state{ConnectionState::disconnected}; Error error{Error::ok}; };
struct TransferResult final { std::size_t bytes{}; Error error{Error::ok}; };
// Transport owns connection lifecycle, not the application's serialization. Transfer may
// make partial progress; would_block is nonfatal. Caller owns buffers until return.
class ITransport {
public:
    virtual ~ITransport() = default;
    [[nodiscard]] virtual TransportStatus status() const noexcept = 0;
    [[nodiscard]] virtual TransferResult send(std::span<const std::byte>) noexcept = 0;
    [[nodiscard]] virtual TransferResult receive(std::span<std::byte>) noexcept = 0;
    virtual void close() noexcept = 0;
};
static_assert(sizeof(RequestId)==8);
} // namespace kritika
