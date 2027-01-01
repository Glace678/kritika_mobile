# Wave 0 progress (evidence, not percentage)

| Item | Status |
|---|---|
| WORK_ROOT 10 GiB startup check | PASS |
| Input subset integrity | PASS |
| Full input set / original-game fidelity | EXCLUDED; UNVERIFIED |
| User-owned server ref read | PASS |
| GCC host FrameArena + ByteCursor | PASS, 61,756 checks / 0 failures |
| Host ASan/UBSan | PASS, leak detection not verified |
| Backup guard + local snapshot fixtures | PASS |
| Worktree ownership fence | PASS, 20 fixtures |
| Lua 5.1.5 / GoogleTest / JDK 21 host smoke | PASS |
| Zig 0.17.1 version probe (not NDK) | PASS |
| Partial Drive bundle readback + local clone/restore | PASS |
| Generic EGL/Mesa readback | PASS, 4,096 pixels, 0 channel mismatches |
| CMake/CTest Android APK and other G/F gates | UNVERIFIED |
| Git CLI push | BLOCKED |
| Wave 0.5 approved freeze | PENDING |
| Four worktrees | NOT CREATED |

See GLOBAL_STATE.json and the actual receipts. No claimed full Wave 0/G/F completion.
