#pragma once
#include "core/contracts/i_vfs_data.hpp"
#include <array>

namespace kritika {
// Linux/Android read-only rooted local file source. Every path component is
// opened with O_NOFOLLOW; directories and nonregular final files are rejected.
// Positional reads can short-read. Single-threaded handle table, stale leases
// cannot access a newly opened file in a reused slot.
class PosixReadOnlyVfs final : public IReadOnlyVfs {
public:
    explicit PosixReadOnlyVfs(std::string_view root) noexcept;
    ~PosixReadOnlyVfs() override;
    PosixReadOnlyVfs(const PosixReadOnlyVfs&) = delete;
    PosixReadOnlyVfs& operator=(const PosixReadOnlyVfs&) = delete;
    [[nodiscard]] bool ready() const noexcept { return root_>=0; }
    [[nodiscard]] Result<FileHandle> open(std::string_view path) noexcept override;
    [[nodiscard]] Result<u64> size(FileHandle file) noexcept override;
    [[nodiscard]] ReadResult read_at(FileHandle file,u64 offset,std::span<std::byte> destination) noexcept override;
    [[nodiscard]] Status close(FileHandle file) noexcept override;
private:
    struct Slot { int fd{-1};u64 generation{0}; };
    static constexpr u64 max_generation=0x00ffffffffffffffull;
    [[nodiscard]] Slot* lookup(FileHandle file) noexcept;
    int root_{-1};
    std::array<Slot,64> slots_{};
};
} // namespace kritika
