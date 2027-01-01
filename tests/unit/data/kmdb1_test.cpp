#include "core/data/kmdb1.hpp"
#include "core/data/schema_metadata.hpp"
#include "core/base/byte_cursor.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <iostream>
#include <random>
#include <vector>
using namespace kritika;
using namespace kritika::data;
using B=std::byte;
int main() {
    constexpr std::array<B,9> check{B{'1'},B{'2'},B{'3'},B{'4'},B{'5'},B{'6'},B{'7'},B{'8'},B{'9'}};
    assert(crc32(check)==0xcbf43926u);
    std::array<B,3> a{B{1},B{2},B{3}};std::array<B,2> b{B{0xff},B{4}};
    std::array<RecordInput,3> ins{{{{1,1},a},{{1,2},{}},{{3,1},b}}};
    auto required=encoded_size(ins);assert(required);
    std::vector<B> bytes(required.value);assert(encode_kmdb1(ins,bytes));
    KmdbView view;assert(view.open(bytes)&&view.record_count()==3);
    auto found=view.lookup({3,1});assert(found&&std::equal(found.value.begin(),found.value.end(),b.begin()));
    assert(view.lookup({1,2})&&view.lookup({1,2}).value.empty());assert(!view.lookup({1,3}));
    auto corrupted=bytes;corrupted.back()^=B{1};assert(!view.open(corrupted)&&view.lookup({3,1}));
    for(std::size_t i=0;i<bytes.size();++i){KmdbView short_view;assert(!short_view.open(std::span(bytes).first(i)));}
    // Recomputed checksums must not bypass structural/overlap/reserved or duplicate validation.
    auto forge=[&](std::size_t entry_offset,u32 value) {
        corrupted=bytes;ByteWriter patch(std::span<B>(corrupted).subspan(entry_offset,4));assert(patch.write_u32(value));
        ByteWriter fix(std::span<B>(corrupted).subspan(24,4));
        assert(fix.write_u32(crc32(std::span(corrupted).subspan(kmdb_header_size,ins.size()*kmdb_entry_size))));
        KmdbView invalid;assert(!invalid.open(corrupted));
    };
    forge(kmdb_header_size+8,1);forge(kmdb_header_size+12,0xffffffffu);
    forge(kmdb_header_size+20,1);forge(kmdb_header_size+kmdb_entry_size+4,1);
    auto unordered=ins;std::swap(unordered[0],unordered[1]);assert(!encoded_size(unordered));
    std::array<B,4> small{};small.fill(B{0xff});assert(!encode_kmdb1(ins,small));for(auto x:small)assert(x==B{0xff});
    std::vector<B> empty(kmdb_header_size);assert(encode_kmdb1({},empty));KmdbView ev;assert(ev.open(empty)&&ev.record_count()==0);
    std::mt19937 rng(12345);std::vector<B> random_bytes(256);
    for(int i=0;i<10000;++i) {
        auto copy=bytes;const auto pos=static_cast<std::size_t>(rng())%copy.size();copy[pos]^=B{1};
        KmdbView f;assert(!f.open(copy));
        const auto n=static_cast<std::size_t>(rng())%random_bytes.size();
        for(std::size_t j=0;j<n;++j)random_bytes[j]=static_cast<B>(rng()&255u);
        (void)f.open(std::span(random_bytes).first(n));
    }
    std::array<FieldSchema,2> columns{{{1,"sample_id",FieldType::integer,false,true},{2,"note",FieldType::utf8,true,false}}};
    std::array<TableSchema,1> tables{{{1,"invented_object",columns}}};assert(validate_schema(tables).error==SchemaError::ok);
    columns[1].name="SAMPLE_ID";assert(validate_schema(tables).error==SchemaError::duplicate_field);
    columns[1].name="note";columns[0].nullable=true;assert(validate_schema(tables).error==SchemaError::bad_primary_key);
    std::cout<<"S1_DATA_PASS (10000 malformed iterations)\n";
}
