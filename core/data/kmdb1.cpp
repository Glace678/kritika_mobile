#include "core/data/kmdb1.hpp"
#include "core/base/byte_cursor.hpp"
#include <array>
#include <cstring>

namespace kritika::data {
namespace {
constexpr std::array<std::byte,5> magic{std::byte{'K'},std::byte{'M'},std::byte{'D'},std::byte{'B'},std::byte{'1'}};
struct Entry { RecordKey key{}; u32 offset{}, length{}, crc{}, reserved{}; };
constexpr auto crc_table() noexcept {
    std::array<u32,256> table{};
    for (u32 i=0;i<256;++i) {
        u32 x=i;
        for (unsigned j=0;j<8;++j) x=(x>>1u)^((x&1u)!=0 ? 0xedb88320u:0u);
        table[i]=x;
    }
    return table;
}
constexpr auto table=crc_table();
bool read_entry(std::span<const std::byte> bytes, std::size_t i, Entry& e) noexcept {
    const auto off=kmdb_header_size + i*kmdb_entry_size;
    if (off>bytes.size() || kmdb_entry_size>bytes.size()-off) return false;
    ByteReader r(bytes.subspan(off,kmdb_entry_size));
    return r.read_u32(e.key.schema)&&r.read_u32(e.key.record)&&r.read_u32(e.offset)&&
           r.read_u32(e.length)&&r.read_u32(e.crc)&&r.read_u32(e.reserved);
}
bool write_entry(ByteWriter& w, const Entry& e) noexcept {
    return w.write_u32(e.key.schema)&&w.write_u32(e.key.record)&&w.write_u32(e.offset)&&
           w.write_u32(e.length)&&w.write_u32(e.crc)&&w.write_u32(e.reserved);
}
bool valid_key(RecordKey k) noexcept { return k.schema!=0 && k.record!=0; }
} // namespace

u32 crc32(std::span<const std::byte> input) noexcept {
    u32 crc=0xffffffffu;
    for (auto b:input) crc=(crc>>8u)^table[(crc^std::to_integer<u8>(b))&255u];
    return crc^0xffffffffu;
}
Result<std::size_t> encoded_size(std::span<const RecordInput> inputs) noexcept {
    if(inputs.size()>kmdb_max_entries) return {0,Error::invalid_argument};
    std::size_t size=kmdb_header_size+inputs.size()*kmdb_entry_size;
    RecordKey prev{};
    bool first=true;
    for(const auto& in:inputs) {
        if(!valid_key(in.key)||(!first&&!(prev<in.key))) return {0,Error::invalid_argument};
        if(!checked_add(size,in.payload.size(),size)||size>kmdb_max_bytes) return {0,Error::insufficient_capacity};
        prev=in.key; first=false;
    }
    return {size,Error::ok};
}
Result<std::size_t> encode_kmdb1(std::span<const RecordInput> inputs,std::span<std::byte> output) noexcept {
    auto plan=encoded_size(inputs);
    if(!plan) return plan;
    if(output.size()<plan.value) return {0,Error::insufficient_capacity};
    auto bytes=output.first(plan.value);
    const auto d=kmdb_header_size+inputs.size()*kmdb_entry_size;
    ByteWriter index(bytes.subspan(kmdb_header_size, d-kmdb_header_size));
    std::size_t offset=d;
    for(const auto& in:inputs) {
        Entry e{in.key,static_cast<u32>(offset),static_cast<u32>(in.payload.size()),crc32(in.payload),0};
        if(!write_entry(index,e)) return {0,Error::invalid_state};
        if(!in.payload.empty()) std::memcpy(bytes.data()+offset,in.payload.data(),in.payload.size());
        offset+=in.payload.size();
    }
    ByteWriter header(bytes.first(kmdb_header_size));
    if(!header.write_bytes(magic)||!header.write_u8(1)||!header.write_u16(0)||
       !header.write_u32(static_cast<u32>(inputs.size()))||!header.write_u32(static_cast<u32>(kmdb_header_size))||
       !header.write_u32(static_cast<u32>(d))||!header.write_u32(static_cast<u32>(bytes.size()))||
       !header.write_u32(crc32(bytes.subspan(kmdb_header_size,d-kmdb_header_size)))||
       !header.write_u32(crc32(bytes.subspan(d)))) return {0,Error::invalid_state};
    return {plan.value,Error::ok};
}
Status KmdbView::open(std::span<const std::byte> input) noexcept {
    if(input.size()<kmdb_header_size||input.size()>kmdb_max_bytes) return {Error::invalid_argument};
    ByteReader r(input.first(kmdb_header_size));
    std::array<std::byte,5> m{};
    u8 version{};u16 flags{};
    u32 count{},idx{},data{},total{},icrc{},dcrc{};
    if(!r.read_bytes(m)||!r.read_u8(version)||!r.read_u16(flags)||!r.read_u32(count)||!r.read_u32(idx)||
       !r.read_u32(data)||!r.read_u32(total)||!r.read_u32(icrc)||!r.read_u32(dcrc)) return {Error::invalid_argument};
    if(m!=magic||version!=1||flags!=0||count>kmdb_max_entries||idx!=kmdb_header_size||total!=input.size()) {
        return {Error::invalid_argument};
    }
    const auto expected=kmdb_header_size+static_cast<std::size_t>(count)*kmdb_entry_size;
    if(data!=expected||data>input.size()) return {Error::invalid_argument};
    if(crc32(input.subspan(idx,data-idx))!=icrc||crc32(input.subspan(data))!=dcrc) return {Error::invalid_argument};
    std::size_t offset=data;RecordKey prev{};
    for(std::size_t i=0;i<count;++i) {
        Entry e{};
        if(!read_entry(input,i,e)||!valid_key(e.key)||(i!=0&&!(prev<e.key))||e.reserved!=0||
           e.offset!=offset||e.length>input.size()-offset) return {Error::invalid_argument};
        if(crc32(input.subspan(offset,e.length))!=e.crc) return {Error::invalid_argument};
        offset+=e.length;prev=e.key;
    }
    if(offset!=input.size()) return {Error::invalid_argument};
    bytes_=input;count_=count;data_offset_=data;
    return {};
}
Result<std::span<const std::byte>> KmdbView::lookup(RecordKey key) const noexcept {
    if(!valid()) return {{},Error::invalid_state};
    std::size_t lo=0,hi=count_;
    while(lo<hi) {
        const auto mid=lo+(hi-lo)/2;
        Entry e{};
        if(!read_entry(bytes_,mid,e)) return {{},Error::invalid_state};
        if(e.key==key) {
            // Defend against accidentally mutable backing even though caller must preserve it.
            if(e.offset<data_offset_||e.offset>bytes_.size()||e.length>bytes_.size()-e.offset) return {{},Error::invalid_state};
            return {bytes_.subspan(e.offset,e.length),Error::ok};
        }
        if(e.key<key) lo=mid+1; else hi=mid;
    }
    return {{},Error::not_found};
}
} // namespace kritika::data
