#include "core/script/lua_sandbox.hpp"
extern "C" {
#include <lua.h>
#include <lauxlib.h>
}
#include <cstdlib>
#include <cmath>
#include <limits>
#include <algorithm>

namespace kritika::script {
namespace {
struct Ctx {
    LuaLimits limits{};
    std::string_view source{};
    std::span<const i32> input{};
    std::span<i32> output{};
    std::size_t bytes{},peak{},out{};
    u32 instructions{};
    LuaStop reason{LuaStop::ok};
};
void* allocate(void* opaque, void* ptr, std::size_t old_size, std::size_t new_size) noexcept {
    auto& c=*static_cast<Ctx*>(opaque);
    if(ptr==nullptr) old_size=0;
    if(old_size>c.bytes) { c.reason=LuaStop::memory_limit; return nullptr; }
    if(new_size==0) {
        std::free(ptr); c.bytes-=old_size; return nullptr;
    }
    const auto retained=c.bytes-old_size;
    if(retained>c.limits.max_memory||new_size>c.limits.max_memory-retained) {
        c.reason=LuaStop::memory_limit;
        return nullptr;
    }
    void* p=std::realloc(ptr,new_size);
    if(p==nullptr) { c.reason=LuaStop::memory_limit; return nullptr; }
    c.bytes=retained+new_size;
    c.peak=std::max(c.peak,c.bytes);
    return p;
}
Ctx& ctx(lua_State* L) noexcept {
    void* p=nullptr;
    (void)lua_getallocf(L,&p);
    return *static_cast<Ctx*>(p);
}
void stop_hook(lua_State* L,lua_Debug*) {
    auto& c=ctx(L);
    if(c.instructions>=c.limits.max_instructions) {
        c.reason=LuaStop::instruction_limit;
        (void)luaL_error(L,"instruction budget");
        return;
    }
    ++c.instructions;
}
bool int32_arg(lua_State* L, i32& out) noexcept {
    if(lua_gettop(L)!=1||lua_type(L,1)!=LUA_TNUMBER) return false;
    const double d=lua_tonumber(L,1);
    if(!std::isfinite(d)||d<static_cast<double>(std::numeric_limits<i32>::min())||
       d>static_cast<double>(std::numeric_limits<i32>::max())||std::trunc(d)!=d) return false;
    out=static_cast<i32>(d);return true;
}
int host_get(lua_State* L) {
    auto& c=ctx(L); i32 index=0;
    if(!int32_arg(L,index)||index<=0||static_cast<std::size_t>(index)>c.input.size()) return luaL_error(L,"host_get invalid index");
    lua_pushnumber(L,static_cast<lua_Number>(c.input[static_cast<std::size_t>(index-1)]));
    return 1;
}
int host_emit(lua_State* L) {
    auto& c=ctx(L);i32 value=0;
    if(!int32_arg(L,value)) return luaL_error(L,"host_emit needs int32");
    if(c.out>=c.output.size()) { c.reason=LuaStop::output_limit; return luaL_error(L,"output budget"); }
    c.output[c.out++]=value;return 0;
}
int protected_run(lua_State* L) {
    auto& c=ctx(L);
    // No luaL_openlibs: no base functions, I/O, OS, debug, package, loader or coroutines.
    lua_pushcfunction(L,host_get);lua_setglobal(L,"host_get");
    lua_pushcfunction(L,host_emit);lua_setglobal(L,"host_emit");
    const char* src=c.source.empty()?"":c.source.data();
    const auto loaded=luaL_loadbuffer(L,src,c.source.size(),"=original_sandbox");
    if(loaded!=0) { if(c.reason==LuaStop::ok)c.reason=loaded==LUA_ERRMEM?LuaStop::memory_limit:LuaStop::script_error;return 0; }
    (void)lua_sethook(L,stop_hook,LUA_MASKCOUNT,1);
    const auto status=lua_pcall(L,0,0,0);
    (void)lua_sethook(L,nullptr,0,0);
    if(status!=0&&c.reason==LuaStop::ok) c.reason=status==LUA_ERRMEM?LuaStop::memory_limit:LuaStop::script_error;
    return 0;
}
} // namespace
LuaRunResult run_lua(std::string_view source,LuaLimits limits,std::span<const i32> input,std::span<i32> output) noexcept {
    if(limits.max_memory<4096||limits.max_memory>16*1024*1024||limits.max_source>64*1024||
       limits.max_instructions==0||limits.max_instructions>10000000u||input.size()>65536||output.size()>65536) return {LuaStop::invalid_limits};
    // Text only. Disallow embedded NUL/ESC so no alternate format or ambiguous tail.
    if(source.size()>limits.max_source||source.find('\0')!=std::string_view::npos||
       source.find(static_cast<char>(0x1b))!=std::string_view::npos) return {LuaStop::source_rejected};
    Ctx c{limits,source,input,output};
    lua_State* L=lua_newstate(allocate,&c);
    if(L==nullptr) return {LuaStop::memory_limit,0,c.peak,c.instructions};
    // All potentially allocating setup/parse/run operations inside a protected call.
    const auto status=lua_cpcall(L,protected_run,nullptr);
    if(status!=0&&c.reason==LuaStop::ok) c.reason=status==LUA_ERRMEM?LuaStop::memory_limit:LuaStop::script_error;
    lua_close(L);
    return {c.reason,c.reason==LuaStop::ok?c.out:0,c.peak,c.instructions};
}
} // namespace kritika::script
