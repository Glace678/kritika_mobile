cmake_minimum_required(VERSION 3.22.1)
project(kritika_android LANGUAGES CXX)
set(KRITIKA_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../../../..")
add_library(kritika_core SHARED
    android_bridge.cpp android_audio.cpp
    "${KRITIKA_ROOT}/core/base/frame_arena.cpp"
    "${KRITIKA_ROOT}/core/audio/mixer.cpp"
    "${KRITIKA_ROOT}/core/ui/ui.cpp")
target_include_directories(kritika_core PRIVATE "${KRITIKA_ROOT}")
target_compile_features(kritika_core PRIVATE cxx_std_20)
target_compile_options(kritika_core PRIVATE -Wall -Wextra -Wpedantic -fvisibility=hidden)
target_link_options(kritika_core PRIVATE "-Wl,-z,max-page-size=16384")
target_link_libraries(kritika_core PRIVATE android log EGL GLESv3 dl)
