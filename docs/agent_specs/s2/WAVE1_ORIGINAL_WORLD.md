# S2 original fixed-step world vertical slice

Bound to original-engine v1.0 contracts at base `8cb1776a0339e036ed6da70ce16d0ab3accfc814`.
This is an independent synthetic action-engine fixture. No third-party game data, character,
level, animation or combat timing has been copied.

## Implementation

- `core/combat/fixed_motion.hpp`: 1/1024-unit integer positions, integer per-tick velocities,
  explicit 60 Hz units, bounded arithmetic, gravity/grounding, jump, integer planar movement
  cap, and exact rational swept-segment vs. axis-aligned box narrowphase.
- `core/world/fixed_world.{hpp,cpp}`: bounded 64-actor / 128-projectile pools, monotonically
  assigned IDs (entity/action/projectile), ordered snapshots, transactional intent validation,
  capacity preflight, actor-local action/stagger clocks, world-clock projectiles, per-actor
  hitstop, melee/projectile hits, deterministic earliest contact (entity ID tie break).
- `core/world/authority_mirror.{hpp,cpp}`: client-facing authoritative snapshot store.
  `queue_intent` does not alter authoritative state. Strictly increasing validated snapshots
  retire acknowledged intents, and remove pending intents for despawned entities. Rendering
  may sample finite clamped interpolation; it never mutates authoritative state. No client
  packet parsing, server session, or authority assertion is implemented here.
- `tools/offline_sim/main.cpp`: isolated fixture executable requires explicit
  `KRITIKA_OFFLINE_SIM_HARNESS=1` at compile time. Synthetic IDs, `ENV=OFFLINE_SIM` and
  `mock_fixture` marker, no network endpoints, account credentials, file access or persistent
  state. The local simulation is not the online authority: online consumers use the mirror.
- Fixed buffers live with caller-owned simulation instances. No heap allocations are required
  by timestep operations. Host unit test confirms zero ordinary `operator new` calls on the
  36,000-step replay (not a process-wide malloc instrumentation claim).
- Movement intent uses tick = current world tick + 1, movement axes in [-1,1], discrete
  original fixture button bits. A malformed, duplicate, unknown, wrong-tick, incompatible
  or over-capacity input batch fails without mutating the timestep state. Simulated actor state
  may be canceled on hit; active action ID is zero outside an action, elapsed ticks are actor-local.
  Frozen actors do not move or consume action/stagger time. World and projectile clocks continue.
  Position y is up; two-dimensional input maps to x/z; exported position and per-second velocity
  use meter units. Snapshot storage is invalidated on any accepted simulation/authority update.
- Action parameters are deliberately synthetic fixture values, not evidence of another title.
  Collision covers melee/projectile segments against actor boxes, not mesh collision, rigid-body
  physics, actor-body blocking, terrain/navmesh, animation or a full combat feature set.
  Mirror accepts trusted source snapshots; it is not authentication or transport.

## Host reproduction

Build outputs must remain outside the agent worktree. Coordinate the build slot lock before
running a command; only one compiler invocation per held global slot.

```bash
out=/workspace/kritika_work/.env_cache/tmp/s2-tests
mkdir -p "$out"
exec 9>/workspace/kritika_work/.env_cache/build_slots/slot2.lock
flock 9
flags=(-std=c++20 -O2 -DNDEBUG -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Werror -I.)
g++ "${flags[@]}" tests/unit/combat/fixed_motion_test.cpp -o "$out/fixed_motion_test"
"$out/fixed_motion_test"
g++ "${flags[@]}" core/world/fixed_world.cpp core/world/authority_mirror.cpp tests/unit/world/fixed_world_test.cpp -o "$out/fixed_world_test"
"$out/fixed_world_test"
g++ "${flags[@]}" -DKRITIKA_OFFLINE_SIM_HARNESS=1 core/world/fixed_world.cpp core/world/authority_mirror.cpp tools/offline_sim/main.cpp -o "$out/offline_sim"
"$out/offline_sim" --ticks 36000
```

GCC 14.2.0 strict Release results:
- 145 primitive/motion/sweep checks, zero failures.
- 289,001 world/mirror/input/capacity/clock/replay checks, zero failures.
- Dual-world replay of 36,000 ticks with reversed input order: identical digest
  `92157e4bd2e1421a`, 921 events; ordinary allocations = 0.
- Offline simulator 36,000 ticks: digest `172de52a8001d0dd`, 605 events. This equals
  600 seconds of simulated fixed-step time, **not** 600 seconds of wall-clock time.

Repeat with `-O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all`
and `ASAN_OPTIONS=detect_leaks=0:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1`: same results.
LeakSanitizer is not enabled due to existing sandbox ptrace restrictions. Compiling the offline
main without its explicit macro was also verified to fail.

No root CMake changes, Android build, real server E2E, actual wall-clock soak, TSan or full
game validation in this S2 checkpoint; these remain unverified or must be integrated by
the commander.
