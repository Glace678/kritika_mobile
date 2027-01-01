# S3 original host RHI/VFX integration baseline

Scope: original demo scene only. No official-game shader, data, client, visual,
audio, names, maps, meshes, animation, or effect assets are used or reproduced.
The output is a host Mesa software-rendering validation, not Android-device or
hardware-GPU acceptance and not a G/F final gate.

## Implemented boundaries

- `gfx::EglRenderDevice` implements the frozen `IRenderDevice` state/token
  ownership boundary: explicit initialize/shutdown; exact extent/token check;
  begin/end/cancel; stale token rejection; no token reuse across restart;
  runtime errors move an active backend to Lost; GLES3/2 pbuffer selection.
  Dynamic EGL and GLES entrypoint linkage, one reusable VBO, vertex/fragment
  shader compilation/linking, triangles/points, clear, bounded RGBA8 readback.
  Host must call methods on a serialized context-owning thread. No Android
  surface or Vulkan path implemented; no depth attachment yet.
- `gfx::SkinningPalette` contains up to 512 row-major affine 3x4 matrices,
  validates finite values and four-influence weights/indices, rejects invalid
  output; distinguishes point vs linear-direction transform. Directions are
  not normal-matrix/inverse-transpose transformations. A GLES3.1+ std430
  compute shader exercises all 512 bones; test dispatches and maps actual
  results for CPU comparison, independent of any existing game.
- `vfx::ParticlePool`: fixed capacity 3500 particles, 128 emitters, packed
  independent position/velocity/lifetime/color/priority arrays. Generation
  handles reject stale slots. No heap in storage/update/spawn/snapshot;
  full pool may evict only lower priority, deterministic dense-index order.
  Existing particles outlive emitter destruction by their stored parameters.
  Partial accepted spawn count is observable and equal-priority saturation
  cannot evict existing instances. Invalid/nonnumeric values rejected.
- Animated original grid/rings/triangles/points harness consumes the RHI and
  `ParticlePool` directly. All 600 frames are rendered to Mesa pbuffer and
  glReadPixels, verified to change; ffmpeg encodes the exact readback stream
  into 10 sampled PNGs and one 10.000 s 60 fps H.264 MP4 without audio.
  No synthesized placeholder view, external content, or raw video committed.

## Standalone reproducible checks

From S3 worktree; all build output goes to private work-root staging:

```bash
B="$WORK_ROOT/.staging/s3-build"
mkdir -p "$B"
F=(-std=c++20 -I. -O2 -g -Wall -Wextra -Werror -Wpedantic -Wconversion -Wsign-conversion)
g++ "${F[@]}" tests/unit/gfx/skinning_test.cpp -o "$B/skinning_test"
g++ "${F[@]}" tests/unit/vfx/particle_pool_test.cpp -o "$B/particle_pool_test"
g++ "${F[@]}" tests/perf/vfx/particle_pool_bench.cpp -o "$B/particle_pool_bench"
g++ "${F[@]}" core/gfx/egl_render_device.cpp tests/unit/gfx/egl_render_device_test.cpp -ldl -o "$B/egl_render_device_test"
g++ "${F[@]}" core/gfx/egl_render_device.cpp tests/unit/gfx/gpu_skinning_parity_test.cpp -ldl -o "$B/gpu_skinning_parity"
g++ "${F[@]}" core/gfx/egl_render_device.cpp shells/linux_headless/procedural_visual.cpp -ldl -o "$B/procedural_visual"
"$B/skinning_test"
"$B/particle_pool_test"
"$B/particle_pool_bench"
export LIBGL_ALWAYS_SOFTWARE=1 LP_NUM_THREADS=2 EGL_PLATFORM=surfaceless
"$B/egl_render_device_test"
"$B/gpu_skinning_parity" shaders_mobile/skinning_compute.comp.glsl
tests/visual/run_s3_visual.sh "$B/procedural_visual" "$B/repro_visual"
```

Compilations in the original run serialized using the shared slot2.lock.
Sanitizer variants add `-O1 -fno-omit-frame-pointer -fsanitize=address,undefined
-fno-sanitize-recover=all -fno-pie -no-pie`. `ASAN_OPTIONS=detect_leaks=0
UBSAN_OPTIONS=halt_on_error=1` passed all four test executables. Actual
LeakSanitizer detect_leaks=1 attempt reported ptrace fatal error; the failed
log is retained. Leak checking itself is NOT RUN, not PASS.

## Auditable actual output

See branch-local `artifacts/staging/s3/`: shader-renderer/vendor/version,
ASan/UBSan logs, 512-bone compute SSBO parity receipt, 3500 particle benchmark,
PNG/MP4 byte and SHA-256 manifest, ffprobe frame-count and duration. Actual
pipeline: Mesa llvmpipe (LLVM 19.1.7, 256-bit), OpenGL ES 3.2 Mesa 25.0.7,
EGL context requested 3. GLES2 fallback written but untested here. Compute
SSBO bindings=80, 2048 compared components, maximum absolute CPU/GLES
difference 4.76837e-07. Particle capacity actual peak 3500. Render produced
600 frames; 599 changed frame-to-frame; minimum non-background pixels=2034.
No glslangValidator, Vulkan, Android artifact, external asset compiler or
game-specific visual fidelity is claimed.
