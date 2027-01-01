#!/usr/bin/env bash
# Deterministic direct GCC verification, without pretending CTest is installed.
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd -P)"
: "${WORK_ROOT:?Source the authorized WORK_ROOT environment first}"
[[ -d "$WORK_ROOT/tmp" && -d "$WORK_ROOT/.env_cache/build_slots" ]] || exit 64
"$root/scripts/disk_guard.sh" "$WORK_ROOT" --cleanup
lock="$WORK_ROOT/.env_cache/build_slots/slot1.lock"
exec 9>"$lock"
flock -x 9
build="$(mktemp -d "$WORK_ROOT/tmp/wave0-host.XXXXXX")"
trap 'rm -f -- "$build/base_tests" "$build/base_tests_san" "$build/bytes_test" "$build/bytes_test_san"; rmdir -- "$build"' EXIT
cd "$root"
cxx="${CXX:-g++}"
flags=(-std=c++20 -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Werror -I.)
src=(core/base/frame_arena.cpp tests/unit/base/frame_arena_test.cpp)
"$cxx" "${flags[@]}" -O2 -DNDEBUG "${src[@]}" -o "$build/base_tests"
"$build/base_tests"
"$cxx" "${flags[@]}" -g -O1 -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all "${src[@]}" -o "$build/base_tests_san"
# LSan cannot be verified under the current ptrace sandbox. ASan & UBSan are tested.
ASAN_OPTIONS=detect_leaks=0 "$build/base_tests_san"
bytes_src=(tests/unit/base/byte_cursor_test.cpp)
"$cxx" "${flags[@]}" -O2 -DNDEBUG "${bytes_src[@]}" -o "$build/bytes_test"
"$build/bytes_test"
"$cxx" "${flags[@]}" -g -O1 -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all "${bytes_src[@]}" -o "$build/bytes_test_san"
ASAN_OPTIONS=detect_leaks=0 "$build/bytes_test_san"
echo 'PASS: direct GCC host foundation + ASan/UBSan (LeakSanitizer not verified)'
