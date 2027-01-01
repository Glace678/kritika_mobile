#pragma once
#include "core/contracts/i_platform_mem.hpp"
namespace kritika {
using InputEventTime = u64; // monotonic nanoseconds, not wall-clock time
enum class TouchPhase : u8 { down, move, up, cancel };
struct TouchEvent final {
    InputEventTime time_ns{}; u32 pointer_id{}; u32 action_index{};
    TouchPhase phase{TouchPhase::down}; Vec2 position{};
};
struct UiIntent final { InputEventTime time_ns{}; u32 action{}; Vec2 position{}; };
struct UiDisplayModel final { u64 revision{}; u32 status_flags{}; float primary_fraction{}; };
class IInputSink {
public:
    virtual ~IInputSink() = default;
    virtual Status on_touch(const TouchEvent&) noexcept = 0;
};
static_assert(sizeof(InputEventTime)==8);
} // namespace kritika
