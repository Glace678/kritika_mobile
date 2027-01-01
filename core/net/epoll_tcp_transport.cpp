#include "core/net/epoll_tcp_transport.hpp"
#include <sys/epoll.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <cerrno>
#include <cstring>
#include <algorithm>
#include <limits>

namespace kritika::net {
namespace {
bool nonfatal_errno(int value) noexcept { return value == EAGAIN || value == EWOULDBLOCK || value == EINTR; }
constexpr std::size_t syscall_limit = static_cast<std::size_t>(std::numeric_limits<ssize_t>::max());
}
EpollTcpTransport::~EpollTcpTransport() { close_descriptors(); }
void EpollTcpTransport::close_descriptors() noexcept {
    if (socket_ >= 0) { (void)::close(socket_); socket_ = -1; }
    if (epoll_ >= 0) { (void)::close(epoll_); epoll_ = -1; }
}
void EpollTcpTransport::fail(Error error) noexcept {
    close_descriptors();
    state_ = {ConnectionState::failed, error};
}
void EpollTcpTransport::close() noexcept { close_descriptors(); state_ = {}; }
Status EpollTcpTransport::connect_ipv4(std::string_view address, u16 port) noexcept {
    if (state_.state != ConnectionState::disconnected) return {Error::invalid_state};
    if (address.empty() || address.size() >= INET_ADDRSTRLEN || address.find('\0') != std::string_view::npos || port == 0) {
        return {Error::invalid_argument};
    }
    char addr[INET_ADDRSTRLEN]{};
    std::memcpy(addr, address.data(), address.size());
    sockaddr_in target{};
    target.sin_family = AF_INET;
    target.sin_port = htons(port);
    if (::inet_pton(AF_INET, addr, &target.sin_addr) != 1) return {Error::invalid_argument};
    socket_ = ::socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (socket_ < 0) { fail(Error::io_error); return {Error::io_error}; }
    epoll_ = ::epoll_create1(EPOLL_CLOEXEC);
    if (epoll_ < 0) { fail(Error::io_error); return {Error::io_error}; }
    epoll_event event{};
    event.events = EPOLLIN | EPOLLOUT | EPOLLRDHUP | EPOLLERR | EPOLLHUP;
    event.data.fd = socket_;
    if (::epoll_ctl(epoll_, EPOLL_CTL_ADD, socket_, &event) < 0) {
        fail(Error::io_error); return {Error::io_error};
    }
    const auto result = ::connect(socket_, reinterpret_cast<const sockaddr*>(&target), sizeof(target));
    if (result == 0) { state_ = {ConnectionState::connected, Error::ok}; return {}; }
    if (errno == EINPROGRESS || errno == EALREADY || errno == EINTR) {
        state_ = {ConnectionState::connecting, Error::ok}; return {};
    }
    fail(Error::io_error);
    return {Error::io_error};
}
Readiness EpollTcpTransport::poll(int timeout_ms) noexcept {
    if (timeout_ms < 0) return {false, false, false, Error::invalid_argument};
    if (epoll_ < 0) return {false, false, false, Error::invalid_state};
    epoll_event event{};
    const auto n = ::epoll_wait(epoll_, &event, 1, timeout_ms);
    if (n == 0 || (n < 0 && errno == EINTR)) return {false, false, false, Error::would_block};
    if (n < 0) { fail(Error::io_error); return {false, false, false, Error::io_error}; }
    if (state_.state == ConnectionState::connecting || (event.events & EPOLLERR) != 0) {
        int socket_error = 0;
        socklen_t size = sizeof(socket_error);
        if (::getsockopt(socket_, SOL_SOCKET, SO_ERROR, &socket_error, &size) < 0 || socket_error != 0) {
            fail(Error::io_error); return {false, false, false, Error::io_error};
        }
        if (state_.state == ConnectionState::connecting) state_ = {ConnectionState::connected, Error::ok};
    }
    // EPOLLRDHUP signals a possible EOF. Do not close until receive has drained data.
    return {(event.events & EPOLLIN) != 0, (event.events & EPOLLOUT) != 0,
            (event.events & (EPOLLRDHUP | EPOLLHUP)) != 0, Error::ok};
}
TransferResult EpollTcpTransport::send(std::span<const std::byte> bytes) noexcept {
    if (state_.state == ConnectionState::connecting) return {0, Error::would_block};
    if (state_.state != ConnectionState::connected) return {0, Error::invalid_state};
    if (bytes.empty()) return {};
    const auto n = ::send(socket_, bytes.data(), std::min(bytes.size(), syscall_limit), MSG_NOSIGNAL);
    if (n > 0) return {static_cast<std::size_t>(n), Error::ok};
    if (n == 0 || nonfatal_errno(errno)) return {0, Error::would_block};
    fail(Error::io_error); return {0, Error::io_error};
}
TransferResult EpollTcpTransport::receive(std::span<std::byte> bytes) noexcept {
    if (state_.state == ConnectionState::connecting) return {0, Error::would_block};
    if (state_.state != ConnectionState::connected) return {0, Error::invalid_state};
    if (bytes.empty()) return {};
    const auto n = ::recv(socket_, bytes.data(), std::min(bytes.size(), syscall_limit), 0);
    if (n > 0) return {static_cast<std::size_t>(n), Error::ok};
    if (n == 0) {
        close_descriptors(); state_ = {ConnectionState::closing, Error::ok};
        return {};
    }
    if (nonfatal_errno(errno)) return {0, Error::would_block};
    fail(Error::io_error); return {0, Error::io_error};
}
} // namespace kritika::net
