# Android source project

When Android SDK platform 34, Build Tools 34, NDK 27.2.12479018, CMake 3.22.1,
JDK 17 and Gradle 8.10.2 are available, run from this directory:

```sh
gradle --no-daemon --max-workers=1 :app:assembleDebug
```

Gradle wrapper properties are versioned; the wrapper JAR/scripts are not fabricated.
The source declares arm64-v8a and armeabi-v7a, the shared C++ runtime, GLES3, and
16 KiB link alignment options. Actual APK build, packaging alignment, device
runtime and ABI interoperability remain UNVERIFIED. The thin Kotlin shell and
native original UI use only generated rectangles and diagnostic audio.
