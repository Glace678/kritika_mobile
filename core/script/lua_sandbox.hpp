#pragma once
#include "core/contracts/i_platform_mem.hpp"
#include <string_view>

namespace kritika::script {
enum class LuaStop : u8 { ok, invalid_limits, source_rejected, memory_limit, instruction_limit,
                          output_limit, script_error };
struct LuaLimits {
    std::size_t max_memory{256*1024};
    std::size_t max_source{16*1024};
    u32 max_instructions{10000};
};
struct LuaRunResult {
    LuaStop stop{};
    std::size_t output_count{};
    std::size_t peak_vm_bytes{};
    u32 instructions_counted{};
};
// Fresh isolated Lua 5.1.5 state, text-only source, no standard libraries.
// Host functions host_get(index, 1-based) and host_emit(int32) only. Host input
// and output are caller-owned non-overlapping spans. Failed runs expose zero
// committed outputs (backing storage can contain uncommitted writes).
// Limits account VM requested heap bytes, and executed Lua VM instruction hooks;
// parser and C functions are bounded separately, not a process sandbox.
[[nodiscard]] LuaRunResult run_lua(std::string_view source, LuaLimits limits,
                                    std::span<const i32> host_input,
                                    std::span<i32> output) noexcept;
} // namespace kritika::script
