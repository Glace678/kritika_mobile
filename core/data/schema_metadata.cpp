#include "core/data/schema_metadata.hpp"

namespace kritika::data {
namespace {
bool alpha(char c) noexcept { return (c>='A'&&c<='Z')||(c>='a'&&c<='z')||c=='_'; }
bool digit(char c) noexcept { return c>='0'&&c<='9'; }
bool identifier(std::string_view value) noexcept {
    if(value.empty()||value.size()>64||!alpha(value.front())) return false;
    for(char c:value) if(!alpha(c)&&!digit(c)) return false;
    return true;
}
// ASCII case-fold identifiers to avoid ambiguity in common SQL metadata adapters.
char fold(char c) noexcept { return c>='A'&&c<='Z' ? static_cast<char>(c-'A'+'a') : c; }
bool equal_id(std::string_view a,std::string_view b) noexcept {
    if(a.size()!=b.size()) return false;
    for(std::size_t i=0;i<a.size();++i) if(fold(a[i])!=fold(b[i])) return false;
    return true;
}
bool supported(FieldType f) noexcept { return f==FieldType::integer||f==FieldType::real||f==FieldType::boolean||f==FieldType::utf8||f==FieldType::bytes; }
}
SchemaValidation validate_schema(std::span<const TableSchema> tables) noexcept {
    if(tables.size()>256) return {SchemaError::too_many_tables,0,0};
    for(std::size_t i=0;i<tables.size();++i) {
        const auto& t=tables[i];
        if(t.id==0||!identifier(t.name)) return {SchemaError::bad_table,i,0};
        for(std::size_t j=0;j<i;++j) if(t.id==tables[j].id||equal_id(t.name,tables[j].name)) return {SchemaError::duplicate_table,i,0};
        if(t.fields.empty()||t.fields.size()>64) return {SchemaError::bad_field_count,i,0};
        std::size_t primary=0;
        for(std::size_t j=0;j<t.fields.size();++j) {
            const auto& f=t.fields[j];
            if(f.id==0||!identifier(f.name)||!supported(f.type)) return {SchemaError::bad_field,i,j};
            for(std::size_t k=0;k<j;++k) if(f.id==t.fields[k].id||equal_id(f.name,t.fields[k].name)) return {SchemaError::duplicate_field,i,j};
            if(f.primary_key) {
                ++primary;
                if(f.nullable||(f.type!=FieldType::integer&&f.type!=FieldType::utf8)) return {SchemaError::bad_primary_key,i,j};
            }
        }
        // Canonical single-field key for this record store; composite keys are future profiles.
        if(primary!=1) return {SchemaError::bad_primary_key,i,0};
    }
    return {};
}
} // namespace kritika::data
