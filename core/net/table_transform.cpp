#include "core/net/table_transform.hpp"
#include <algorithm>

namespace kritika::net {
u8 TableTransform::row(u32 x) noexcept {
    u32 sum = x + 4u;
    for (unsigned shift : {8u, 16u, 24u}) sum += (73u * ((x >> shift) & 255u)) ^ 21u;
    return static_cast<u8>(sum & 255u);
}
void TableTransform::apply(std::span<std::byte> data) noexcept {
    std::size_t pos = 0;
    while (pos < data.size()) {
        const auto span = std::min(data.size() - pos, static_cast<std::size_t>(256u - (counter_ & 255u)));
        u32 index_row = row(counter_);
        for (std::size_t i = 0; i < span; ++i, ++counter_, ++index_row) {
            const auto column = std::to_integer<u8>(data[pos + i]);
            data[pos + i] = table_[((index_row & 255u) << 8u) | column];
        }
        pos += span;
    }
}
Status TableTransform::apply_at(std::span<std::byte> data, std::size_t offset, std::size_t length) noexcept {
    if (offset > data.size() || length > data.size() - offset) return {Error::invalid_argument};
    apply(data.subspan(offset, length));
    return {};
}
} // namespace kritika::net
