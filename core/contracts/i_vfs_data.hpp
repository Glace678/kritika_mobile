#pragma once

// Original-engine v1.0 contract. No application-specific paths, assets or data formats.
#include "core/contracts/i_platform_mem.hpp"

#include <string_view>

namespace kritika {

struct FileHandle final {
    u64 value{0};
    [[nodiscard]] constexpr explicit operator bool() const noexcept { return value != 0; }
};

struct ReadResult final {
    std::size_t bytes_read{0};
    Error error{Error::ok};
    [[nodiscard]] constexpr explicit operator bool() const noexcept { return error == Error::ok; }
};

// A read-only byte source. Opening a handle grants a lease valid until close; the provider
// owns backing storage. read_at does not mutate a shared position. EOF is a successful short
// read. Providers define path namespace independently of the caller.
class IReadOnlyVfs {
public:
    virtual ~IReadOnlyVfs() = default;
    [[nodiscard]] virtual Result<FileHandle> open(std::string_view path) noexcept = 0;
    [[nodiscard]] virtual Result<u64> size(FileHandle file) noexcept = 0;
    [[nodiscard]] virtual ReadResult read_at(FileHandle file, u64 offset,
                                             std::span<std::byte> destination) noexcept = 0;
    [[nodiscard]] virtual Status close(FileHandle file) noexcept = 0;
};

static_assert(sizeof(FileHandle) == sizeof(u64));
static_assert(std::is_trivially_copyable_v<FileHandle>);

}  // namespace kritika
