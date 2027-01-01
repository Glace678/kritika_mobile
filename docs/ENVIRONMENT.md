# Observed environment

Tool lock: **PARTIAL_BLOCKED**

| Tool | State | Path |
|---|---|---|
| git | PRESENT | /usr/local/bin/git |
| g++ | PRESENT | /usr/bin/x86_64-linux-gnu-g++-14 |
| gcc | PRESENT | /usr/bin/x86_64-linux-gnu-gcc-14 |
| cmake | MISSING | — |
| ninja | MISSING | — |
| clang++ | MISSING | — |
| java | PRESENT | /usr/lib/jvm/java-21-openjdk-amd64/bin/java |
| javac | MISSING | — |
| gradle | MISSING | — |
| adb | MISSING | — |
| sdkmanager | MISSING | — |
| zstd | PRESENT | /usr/bin/zstd |
| readelf | PRESENT | /usr/bin/x86_64-linux-gnu-readelf |
| rclone | PRESENT | /usr/bin/rclone |

Host CMake/Ninja: False
Android SDK/NDK/Gradle: False

Observed presence is not APK or device acceptance. Unavailable items remain blocked.
Host direct GCC testing is separately recorded in artifacts/.

Verified toolpool JDK 21 is for host/server compilation only; Android JDK 17 remains missing.
Zig verified by version probe only; no Android cross-link or APK proof.

Host EGL runtime smoke verified: GLES 3.2 / Mesa llvmpipe, 4,096 pixels, zero channel mismatches; Android GPU and formal visual gates are unverified.
