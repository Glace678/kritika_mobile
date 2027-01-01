# S4 original audio, UI and Android application slice

Actual GCC C++20 release and ASan/UBSan host tests:
- 13,663 audio checks: fixed 8-voice copy-owned PCM, generation handle, finite/capacity
  validation, per-frame stereo pan/attenuation, loop/stop/clip and WAV format.
- 3,901 UI checks: timestamp order, action index, ten simultaneous contacts,
  invalid input, clipped 2D indexed batches and capacity, glyph metadata LRU,
  immutable revisioned MVI store.
- 48,000Hz stereo PCM16 diagnostic click WAV, 4,800 frames; no copyrighted audio or music.
- LeakSanitizer not verified under ptrace sandbox.

Android source: Kotlin GLSurfaceView thin shell with queued monotonic event dispatch,
native GLES 3 indexed UI batching, original rectangle layout, dynamic NDK AAudio
48k stereo stream implementation and atomic click request; generic OpenSL presence
probe only. AAudio/device playback, OpenSL playback, Noto CJK glyph rasterization,
full panel content, Kotlin/Gradle/JNI compilation, 16 KiB APK alignment and device
acceptance are not proven. No Android SDK/NDK is installed in this executor.

Host test:
```bash
g++ -std=c++20 -O2 -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Werror -I. core/audio/mixer.cpp tests/unit/audio/mixer_test.cpp -ldl -o /tmp/audio_test
/tmp/audio_test /tmp/diagnostic.wav
g++ -std=c++20 -O2 -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Werror -I. core/ui/ui.cpp tests/unit/ui/ui_test.cpp -o /tmp/ui_test
/tmp/ui_test
```
Add -g -O1 -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all
and ASAN_OPTIONS=detect_leaks=0 for sanitizer verification.
