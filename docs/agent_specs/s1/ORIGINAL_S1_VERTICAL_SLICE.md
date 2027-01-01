# S1 original-engine vertical slice

Base: frozen original-engine contracts at `8cb1776a0339e036ed6da70ce16d0ab3accfc814`.
Only S1-owned files are written. This is a bounded local host slice, not an existing
game client or a complete live service protocol implementation.

## Components / integration source list

| Target | Sources |
| --- | --- |
| Original read-only VFS | `core/base/posix_vfs.cpp` |
| Session transport | `core/net/epoll_tcp_transport.cpp` |
| User-owned wire adapter | `core/net/bounded_framer.cpp`, `core/net/table_transform.cpp` |
| Original KMDB1 record store | `core/data/kmdb1.cpp`, `core/data/schema_metadata.cpp` |
| Original constrained Lua bridge | `core/script/lua_sandbox.cpp` + locally verified Lua 5.1.5 VM and auxiliary API |
| Tests | `tests/unit/base/posix_vfs_test.cpp`, `tests/unit/net/s1_net_test.cpp`, `tests/unit/data/kmdb1_test.cpp`, `tests/unit/script/lua_sandbox_test.cpp` |

Linux/Android POSIX transport/VFS; compile VFS with `_FILE_OFFSET_BITS=64`;
`-std=c++20`. No host package manager fetch or original-game content. For Lua,
include the downloaded, verified 5.1.5 `src` directory, and compile precisely:
`lapi lcode ldebug ldo ldump lfunc lgc llex lmem lobject lopcodes lparser lstate
lstring ltable ltm lundump lvm lzio lauxlib` (.c). No standard Lua libraries,
package loaders, I/O or OS libraries linked/opened in the original-engine sandbox.
Use local archive paths in `docs/TOOL_LOCK.json`; never commit game scripts or tables.
Stand-alone sanitized host suite (acquires global slot2, serial compilers,
temporary output removed at exit):

```sh
tests/integration/live_server_e2e_s1_host/run.sh \
  /workspace/kritika_work \
  /workspace/kritika_work/tools_pool/lua-5.1.5/src \
  /workspace/kritika_work/tools_pool/jdk-21.0.13.1+2 \
  /workspace/kritika_work/_readonly_refs/provided_server_contract_subset
```

## Protocol evidence, strict scope

Only the six-byte generic framing and table arithmetic from the user-provided,
user-owned server subset were implemented as an explicit adapter. The immutable
input hashes read on this machine are:

- `FrameCodec.java`: `d0323bd6dd344f060d7b3bcf9f45e03259e0d101bae2bc46981204e0bec72aa1`
- `SboxCryptor.java`: `c76cb5080f0a608a47c3d724b5144c071c230818d53277449011046f83fa5f3e`

Observed interface: little-endian u16 total length including six-byte header,
little-endian u16 stream profile, and two payload-tail bytes at offset four.
Length is bounded to 65535 by encoding and u16; decoder rejects undersized,
unknown stream profile, or configurable tighter local bounds. Bytes beginning
at offset four are explicitly treated as opaque pending actual session cipher.
No packet dictionary, original-game data, login flows, appearance transforms,
combat actions, or container/body heuristics. No source from the server is
committed. `TableTransform` requires an external explicitly supplied immutable
table and initial unsigned counter; counter wrap is defined and checked.
No original tables, keys, credentials or inferred handshakes.
The table transform is compatibility arithmetic, NOT a security primitive.

Differential test compiles the two exact read-only Java source files using JDK21
and only temporary interface/compile-dependency stubs. The unadmitted
`GameBatch.appearance` stub throws if accidentally called. 23 output lines
compare byte hashes, validation verdicts, synthetic directional-table transforms,
offsets and signed/unsigned counter boundary behavior. This does not verify
the actual session handshake or true server integration.

## Original KMDB1 format (version 1)

Header is 32 bytes: magic `KMDB1` (5), version (u8), flags (u16=0), six u32
fields: count, index_offset, data_offset, total_size, index_crc32, payload_crc32.
All LE; index offset must equal 32. Entry is 24 bytes: u32 schema_id, u32 record_id,
u32 absolute_offset, u32 length, u32 record_crc32, u32 reserved=0. Strictly
ascending unique nonzero key pairs, contiguous payloads without gaps/overlaps,
exact end size, explicit 65536 entry/64 MiB cap. Empty record store and zero-length
records supported. Successful reader borrows immutable backing bytes, validates
CRC32 and complete canonical structure before changing its current view. CRC32
is accidental-corruption detection, not authentication. Encoder requires
nonoverlapping inputs/output, checks size before mutation. Schema metadata
validator uses generic identifier/field types, case-fold duplicate detection,
one nonnullable supported-type key. No official 137-table data was loaded or
reproduced; integration with a user-approved concrete schema is a future step.

## Safety and limitations

- Epoll TCP uses numeric IPv4 only, explicit caller-driven lifecycle, no DNS,
  no unbounded transmit queue, no implicit reconnection, uses MSG_NOSIGNAL.
  EPOLLRDHUP does not discard pending data. Poll is level-triggered and writable
  readiness may remain set; the caller owns wait/pump policy.
- Root path is supplied by trusted caller; all relative VFS path segments
  use openat/O_NOFOLLOW, final regular-file check, bounded 64 handles with
  generation counters, explicit positional short reads. Filesystem sandbox
  does not replace dedicated process/mount isolation of an untrusted root.
- Fresh minimal Lua state, no standard libraries, rejects binary and NUL
  source. Lua requested heap bytes, VM count hook, source bytes, host input
  and host output capacities are bounded. Host calls only deterministic int32
  get/emit. No process/RCE guarantee is made for hostile code in a legacy runtime;
  production untrusted execution still needs a process/OS isolation policy.
  Failed script's output is not committed (read zero outputs).
- Real `kritika_zero` login/session/gameplay E2E remains UNVERIFIED: full source,
  actual table assets/approved wire schemas and service runtime are not admitted/
  present in this subset. Only isolated loopback and Java source differential.
- No CMake/Ninja/NDK/APK claim from this stand-alone suite. LeakSanitizer
  reports fatal under this executor's ptrace restrictions; detect_leaks disabled
  for actual ASan/UBSan run. Address and undefined behavior checks active for all
  S1 targets and compiled Lua VM. No LSan PASS claimed.
