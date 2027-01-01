#!/usr/bin/env bash
# Local differential test against two explicitly supplied source files.
# This is NOT a real service E2E; stubs exist only to compile unused dependencies.
set -euo pipefail
if [[ $# -ne 3 ]]; then echo "Usage: $0 <server-subset-dir> <JAVA_HOME> <existing-external-build-dir>" >&2; exit 2; fi
refs="$(realpath "$1")";java_home="$(realpath "$2")";output="$(realpath "$3")"
repo="$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"
here="$repo/tests/integration/live_server_e2e_wire_diff"
[[ "$output/" != "$repo/"* ]] || { echo "Build directory must be external" >&2; exit 2; }
[[ -d "$output" ]] || { echo 'External build directory missing' >&2;exit 2; }
build="$(mktemp -d "$output/wire-diff-XXXXXX")"
trap 'rm -rf -- "$build"' EXIT
mkdir -p "$build"/{stubs/org/{jfzr/{crypto,protocol,util},slf4j},classes}
cat > "$build/stubs/org/jfzr/crypto/ICryptor.java" <<'JAVA'
package org.jfzr.crypto;
public interface ICryptor {
  String name(); byte[] encode(byte[] p,int o,int n);byte[] decode(byte[] p,int o,int n);
  void encodeInPlace(byte[] p,int o,int n);void decodeInPlace(byte[] p,int o,int n);ICryptor fresh();
}
JAVA
cat > "$build/stubs/org/jfzr/protocol/Packet.java" <<'JAVA'
package org.jfzr.protocol;
public record Packet(int opcode,byte[] body) {}
JAVA
cat > "$build/stubs/org/jfzr/protocol/GameBatch.java" <<'JAVA'
package org.jfzr.protocol;
public final class GameBatch {
  public static byte[] appearance(int opcode,byte[] body){ throw new UnsupportedOperationException("unadmitted dependency"); }
}
JAVA
cat > "$build/stubs/org/jfzr/util/Hex.java" <<'JAVA'
package org.jfzr.util;
public final class Hex { public static String toHex(byte[] p,int o,int n){return "";}}
JAVA
cat > "$build/stubs/org/slf4j/Logger.java" <<'JAVA'
package org.slf4j;
public interface Logger {void warn(String message,Object... args);}
JAVA
cat > "$build/stubs/org/slf4j/LoggerFactory.java" <<'JAVA'
package org.slf4j;
public final class LoggerFactory { public static Logger getLogger(Class<?> c){return (m,a)->{};} }
JAVA
# Synthetic directional tables only; not game assets or actual session keys.
python3 - "$build/classes" <<'PY'
import pathlib,sys
d=pathlib.Path(sys.argv[1]);a=bytearray(65536);b=bytearray(65536)
for row in range(256):
    for col in range(256):
        v=(row+col*7+3)&255
        a[row*256+col]=v;b[row*256+v]=col
(d/"sbox_encode.bin").write_bytes(a);(d/"sbox_decode.bin").write_bytes(b)
PY
mapfile -d '' -t stubs < <(find "$build/stubs" -name '*.java' -print0)
"$java_home/bin/javac" -d "$build/classes" "$refs/FrameCodec.java" "$refs/SboxCryptor.java" \
  "${stubs[@]}" "$here/Oracle.java"
"$java_home/bin/java" -cp "$build/classes" Oracle > "$build/java.txt"
g++ -std=c++20 -I"$repo" -Wall -Wextra -Wpedantic -O1 -g -fno-omit-frame-pointer \
  -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie \
  "$repo/core/net/bounded_framer.cpp" "$repo/core/net/table_transform.cpp" "$here/wire_reference_cli.cpp" \
  -o "$build/native"
ASAN_OPTIONS=detect_leaks=0 "$build/native" > "$build/cpp.txt"
diff -u "$build/java.txt" "$build/cpp.txt"
printf 'S1_JAVA_SOURCE_DIFFERENTIAL_PASS lines=%s\n' "$(wc -l < "$build/cpp.txt")"
