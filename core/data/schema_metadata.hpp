#pragma once
#include "core/contracts/i_platform_mem.hpp"
#include <string_view>

namespace kritika::data {
// Generic typed schema metadata; independent of any concrete game tables.
enum class FieldType : u8 { integer, real, boolean, utf8, bytes };
struct FieldSchema {
    u32 id{}; std::string_view name{}; FieldType type{};
    bool nullable{}; bool primary_key{};
};
struct TableSchema {
    u32 id{}; std::string_view name{}; std::span<const FieldSchema> fields{};
};
enum class SchemaError : u8 { ok, too_many_tables, bad_table, duplicate_table, bad_field_count,
                              bad_field, duplicate_field, bad_primary_key };
struct SchemaValidation { SchemaError error{}; std::size_t table_index{}, field_index{}; };
[[nodiscard]] SchemaValidation validate_schema(std::span<const TableSchema> tables) noexcept;
} // namespace kritika::data
