#pragma once

// Generic byte-oriented primitives. No packet schema or application protocol.
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <type_traits>

namespace kritika {

// The caller retains ownership of its storage for the life of the cursor/views.
// Failed operations never advance position or modify destination arguments.
// Cursors are not synchronized; serialize accesses to overlapping mutable storage.
class ByteReader final {
public:
    explicit constexpr ByteReader(std::span<const std::byte> source) noexcept : source_(source) {}

    [[nodiscard]] constexpr std::size_t position() const noexcept { return position_; }
    [[nodiscard]] constexpr std::size_t remaining() const noexcept { return source_.size() - position_; }
    [[nodiscard]] constexpr std::span<const std::byte> remaining_view() const noexcept {
        return source_.subspan(position_);
    }

    [[nodiscard]] bool read_u8(std::uint8_t& value) noexcept { return read_little_endian(value); }
    [[nodiscard]] bool read_u16(std::uint16_t& value) noexcept { return read_little_endian(value); }
    [[nodiscard]] bool read_u32(std::uint32_t& value) noexcept { return read_little_endian(value); }
    [[nodiscard]] bool read_u64(std::uint64_t& value) noexcept { return read_little_endian(value); }

    // Overlap-safe copy; destination may alias the reader's backing bytes.
    [[nodiscard]] bool read_bytes(std::span<std::byte> destination) noexcept {
        if (destination.size() > remaining()) {
            return false;
        }
        if (!destination.empty()) {
            std::memmove(destination.data(), source_.data() + position_, destination.size());
        }
        position_ += destination.size();
        return true;
    }

    // A borrowed, non-owning view. A failed request preserves the previous view.
    [[nodiscard]] constexpr bool read_view(std::size_t count, std::span<const std::byte>& output) noexcept {
        if (count > remaining()) {
            return false;
        }
        output = source_.subspan(position_, count);
        position_ += count;
        return true;
    }

    [[nodiscard]] constexpr bool skip(std::size_t count) noexcept {
        if (count > remaining()) {
            return false;
        }
        position_ += count;
        return true;
    }

private:
    template <typename UInt>
    [[nodiscard]] bool read_little_endian(UInt& output) noexcept {
        static_assert(std::is_unsigned_v<UInt> && sizeof(UInt) <= sizeof(std::uint64_t));
        if (sizeof(UInt) > remaining()) {
            return false;
        }
        std::uint64_t value = 0;
        for (std::size_t i = 0; i < sizeof(UInt); ++i) {
            value |= std::to_integer<std::uint64_t>(source_[position_ + i]) << (8U * i);
        }
        output = static_cast<UInt>(value);
        position_ += sizeof(UInt);
        return true;
    }

    std::span<const std::byte> source_;
    std::size_t position_{0};
};

// The caller retains ownership of its backing storage. Every operation either
// writes its complete value and advances position, or writes nothing and stays put.
class ByteWriter final {
public:
    explicit constexpr ByteWriter(std::span<std::byte> destination) noexcept : destination_(destination) {}

    [[nodiscard]] constexpr std::size_t position() const noexcept { return position_; }
    [[nodiscard]] constexpr std::size_t remaining() const noexcept { return destination_.size() - position_; }
    [[nodiscard]] constexpr std::span<const std::byte> written_view() const noexcept {
        return destination_.first(position_);
    }

    [[nodiscard]] bool write_u8(std::uint8_t value) noexcept { return write_little_endian(value); }
    [[nodiscard]] bool write_u16(std::uint16_t value) noexcept { return write_little_endian(value); }
    [[nodiscard]] bool write_u32(std::uint32_t value) noexcept { return write_little_endian(value); }
    [[nodiscard]] bool write_u64(std::uint64_t value) noexcept { return write_little_endian(value); }

    // memmove supports source views into overlapping portions of destination.
    [[nodiscard]] bool write_bytes(std::span<const std::byte> source) noexcept {
        if (source.size() > remaining()) {
            return false;
        }
        if (!source.empty()) {
            std::memmove(destination_.data() + position_, source.data(), source.size());
        }
        position_ += source.size();
        return true;
    }

private:
    template <typename UInt>
    [[nodiscard]] bool write_little_endian(UInt value) noexcept {
        static_assert(std::is_unsigned_v<UInt> && sizeof(UInt) <= sizeof(std::uint64_t));
        if (sizeof(UInt) > remaining()) {
            return false;
        }
        const auto wide = static_cast<std::uint64_t>(value);
        for (std::size_t i = 0; i < sizeof(UInt); ++i) {
            const auto octet = static_cast<unsigned char>((wide >> (8U * i)) & 0xffU);
            destination_[position_ + i] = static_cast<std::byte>(octet);
        }
        position_ += sizeof(UInt);
        return true;
    }

    std::span<std::byte> destination_;
    std::size_t position_{0};
};

}  // namespace kritika
