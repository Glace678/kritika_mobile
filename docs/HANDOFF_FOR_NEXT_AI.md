# Handoff — first green original vertical slice

Eight v1 contracts owner-approved, frozen at 8cb1776a0339e036ed6da70ce16d0ab3accfc814. Four worktrees independently tested and fenced; ordered integration S1 -> S2 -> S3 -> S4. Real Release and ASan+UBSan CMake/Ninja each 19/19 CTest after fixing release assertion side effects (tests use -UNDEBUG); no LSan. Candidate SHAs in GLOBAL_STATE. Logs under artifacts/wave1_integration and artifacts/staging.

- S1 bounded framing/table transform, VFS, epoll loopback, KMDB1 generic fixture, real Lua 5.1.5 limited sandbox. Java differential passed; true service E2E and 137-table coverage incomplete.
- S2 deterministic fixed-point 60Hz world, authority mirror, separate offline harness; 36,000 ticks = 600 simulated seconds, not wall time. More action/world semantics remain.
- S3 Mesa GLES3.2 llvmpipe real readback, 512-bone GPU compute mathematical parity, 3500 particles x 6000 ticks, 10 original PNGs and 600-frame 60fps 10s silent video. Vulkan/depth/mobile surface and shader validator unverified.
- S4 headless 48kHz spatial mixer and diagnostic WAV, bounded 10-contact UI/MVI batch/LRU; Kotlin/JNI/Gradle/Manifest source exists. Full Android app integration, device AAudio, Noto rasterization unverified.
- Zig real aarch64 and ARMv7 Linux musl core shared libraries, 16KiB aligned LOAD segments; not Android, not runtime-tested, no Lua in cross builds. Android target lacks libc; G35 not passed.
- Host and Zig SOs under artifacts/local (snapshot, not tracked). SHA and receipts tracked. CMake/Ninja pinned wheel and binary hashes included.
- Git CLI BLOCKED_NO_CLI_CRED. API exact content mirror can have different commit SHAs. Drive external ledger is authoritative for ID/digest/restore and readback. No unattended 72-hour guarantee.

Next: RESUME_HERE, iterate verified slices; gates G/F all UNVERIFIED unless independently measured. Strict server and original Drive folders read-only, original synthetic assets only.
