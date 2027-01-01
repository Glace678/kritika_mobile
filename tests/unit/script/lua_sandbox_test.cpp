#include "core/script/lua_sandbox.hpp"
#include <array>
#include <cassert>
#include <iostream>
#include <string>
using namespace kritika;
using namespace kritika::script;
int main(){
    const std::array<i32,3> in{4,-8,23};std::array<i32,4> out{};LuaLimits lim{};
    auto pass=run_lua("local s=host_get(1)+host_get(2); host_emit(s); host_emit(host_get(3)*2)",lim,in,out);
    assert(pass.stop==LuaStop::ok&&pass.output_count==2&&out[0]==-4&&out[1]==46&&pass.peak_vm_bytes<=lim.max_memory);
    assert(pass.instructions_counted>0&&pass.instructions_counted<=lim.max_instructions);
    assert(run_lua("while true do end",lim,in,out).stop==LuaStop::instruction_limit);
    auto budget=run_lua("host_emit(1); host_emit(2); host_emit(3); host_emit(4); host_emit(5)",lim,in,out);
    assert(budget.stop==LuaStop::output_limit&&budget.output_count==0);
    for(auto script:{"os.execute('x')","io.open('x')","require('x')","debug.getregistry()","loadstring('return 1')",
                     "host_get(0)","host_emit(1.5)","host_emit(0/0)","host_emit('4')"}) {
        auto failure=run_lua(script,lim,in,out);assert(failure.stop==LuaStop::script_error&&failure.output_count==0);
    }
    LuaLimits tight{32768,16384,1000000};auto mem=run_lua("local a={}; for i=1,100000 do a[i]=i end",tight,in,out);
    assert(mem.stop==LuaStop::memory_limit&&mem.peak_vm_bytes<=tight.max_memory);
    assert(run_lua("local x=(",lim,in,out).stop==LuaStop::script_error);
    std::string bytecode(1,static_cast<char>(27));assert(run_lua(bytecode,lim,in,out).stop==LuaStop::source_rejected);
    lim.max_instructions=0;assert(run_lua("",lim,in,out).stop==LuaStop::invalid_limits);
    std::cout<<"S1_LUA_PASS\n";
}
