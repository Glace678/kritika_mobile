# Wave 1 — first integrated original vertical slice
| Scope | Observed state | Evidence |
|---|---|---|
| Wave 0.5 | PASS | 8 header hashes; owner approval; four branch fences |
| Host integration | PASS | CMake 3.31.6, Ninja 1.11.1, 19/19 CTest |
| Sanitizers | PASS | 19/19 ASan+UBSan; no LSan |
| S1 | PARTIAL | VFS, frame/transform, epoll loopback, KMDB1 fixture, real Lua 5.1.5; 137 tables and true server E2E unverified |
| S2 | PARTIAL | Fixed-world 60Hz, authority mirror, 36k ticks / 600s simulated (not wall time) |
| S3 | PARTIAL | Mesa EGL/GLES 3.2 llvmpipe; real 512-bone GPU compute parity; 3500 particles; 10 PNGs, 600-frame 10s video |
| S4 | PARTIAL | 48kHz mixer, 10-contact UI, Android source; Android device and APK unverified |
| Zig | PASS non-Android static ELF | aarch64/armv7 Linux musl 16KiB PT_LOAD; not run on target |
| GitHub | CLI BLOCKED, API mirror pending | external ledger records transport-specific refs |
| Drive | Prior checkpoint verified; new pending | external ledger records ID, digest, bundle restore |

G00–G40/G40a/G40b and F01–F08 remain UNVERIFIED unless separately satisfied. No full Wave 1–4 completion. Logs in artifacts/wave1_integration and artifacts/staging.
