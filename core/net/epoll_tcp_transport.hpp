#pragma once
#include "core/contracts/i_net_session.hpp"
#include <string_view>

namespace kritika::net {
struct Readiness {
    bool readable{};
    bool writable{};
    bool peer_hangup{};
    Error error{Error::ok};
};

// Linux/Android numeric IPv4 TCP, nonblocking; single-thread ownership.
// No DNS or application handshake. Caller drives poll and partial send/receive.
// No unbounded send queue. Shutdown/EOF is explicit in status.
class EpollTcpTransport final : public ITransport {
public:
    EpollTcpTransport() noexcept = default;
    ~EpollTcpTransport() override;
    EpollTcpTransport(const EpollTcpTransport&) = delete;
    EpollTcpTransport& operator=(const EpollTcpTransport&) = delete;
    [[nodiscard]] Status connect_ipv4(std::string_view address, u16 port) noexcept;
    [[nodiscard]] Readiness poll(int timeout_ms) noexcept;
    [[nodiscard]] TransportStatus status() const noexcept override { return state_; }
    [[nodiscard]] TransferResult send(std::span<const std::byte> bytes) noexcept override;
    [[nodiscard]] TransferResult receive(std::span<std::byte> bytes) noexcept override;
    void close() noexcept override;
private:
    void close_descriptors() noexcept;
    void fail(Error error) noexcept;
    int socket_{-1};
    int epoll_{-1};
    TransportStatus state_{};
};
} // namespace kritika::net
