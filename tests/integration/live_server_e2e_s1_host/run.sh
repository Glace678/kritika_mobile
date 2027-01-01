#!/usr/bin/env bash
# Reproducible standalone host test while CMake/Ninja are unavailable.
# Exact source list, instrumented Lua C runtime + bridge, no game data.
set -euo pipefail
if [[ $# -ne 4 ]]; then
  echo "Usage: $0 <WORK_ROOT> <verified-lua-src-dir> <verified-jdk-home> <readonly-java-subset>" >&2
  exit 2
fi
work_root="$(realpath "$1")";lua="$(realpath "$2")";jdk="$(realpath "$3")";refs="$(realpath "$4")"
repo="$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"
[[ -d "$work_root/tmp" && -d "$work_root/.env_cache/build_slots" ]] || exit 2
if [[ ! -d "$lua" || ! -x "$jdk/bin/java" || ! -r "$refs/FrameCodec.java" || ! -r "$refs/SboxCryptor.java" ]]; then
  echo 'Verified tool or server subset missing' >&2; exit 2
fi
# Root-controlled global slot; only one serial compiler process in this test.
exec 9>"$work_root/.env_cache/build_slots/slot2.lock"
flock -w 120 9
build="$(mktemp -d "$work_root/tmp/s1-host-XXXXXX")"
trap 'rm -rf -- "$build"' EXIT
cd "$repo"
flags=(-std=c++20 -D_FILE_OFFSET_BITS=64 -I. -O1 -g -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion
       -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie)
cflags=(-std=c99 -I"$lua" -g -O1 -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all)
g++ "${flags[@]}" core/net/epoll_tcp_transport.cpp core/net/bounded_framer.cpp core/net/table_transform.cpp tests/unit/net/s1_net_test.cpp -o "$build/net"
g++ "${flags[@]}" core/data/kmdb1.cpp core/data/schema_metadata.cpp tests/unit/data/kmdb1_test.cpp -o "$build/data"
g++ "${flags[@]}" core/base/posix_vfs.cpp tests/unit/base/posix_vfs_test.cpp -o "$build/vfs"
# Only Lua VM/compiler and auxiliary API; no io/os/package/debug/base libraries linked or opened.
lua_sources=(lapi lcode ldebug ldo ldump lfunc lgc llex lmem lobject lopcodes lparser lstate lstring ltable ltm lundump lvm lzio lauxlib)
mkdir "$build/luaobj"
for src in "${lua_sources[@]}";do gcc "${cflags[@]}" -c "$lua/$src.c" -o "$build/luaobj/$src.o";done
ar rcs "$build/liblua_vm.a" "$build/luaobj/"*.o
g++ "${flags[@]}" -I"$lua" core/script/lua_sandbox.cpp tests/unit/script/lua_sandbox_test.cpp "$build/liblua_vm.a" -lm -o "$build/lua"
# LeakSanitizer ptrace is disallowed by this executor; address+UB checks still active.
export ASAN_OPTIONS=detect_leaks=0
for test in net data vfs lua; do "$build/$test"; done
tests/integration/live_server_e2e_wire_diff/run.sh "$refs" "$jdk" "$build"
echo S1_SANITIZED_HOST_SUITE_PASS
