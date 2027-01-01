#pragma once
#include "core/contracts/i_ui_input.hpp"
#include <array>
namespace kritika::ui {
struct Contact final { u32 id{}; Vec2 position{}; InputEventTime time_ns{}; bool active{}; };
class TouchTracker final : public IInputSink {
public:
    static constexpr std::size_t capacity=10;
    Status on_touch(const TouchEvent&) noexcept override;
    [[nodiscard]] std::span<const Contact> contacts() const noexcept {return contacts_;}
    [[nodiscard]] std::size_t active_count() const noexcept;
private:
    std::array<Contact,capacity> contacts_{};
    InputEventTime last_time_{};
};
struct Rect final { float x{},y{},w{},h{}; };
struct Vertex final { float x{},y{},u{},v{}; u32 rgba{}; };
class Batch2D final {
public:
    static constexpr std::size_t max_quads=256;
    void reset(Rect viewport) noexcept;
    [[nodiscard]] Status add_rect(Rect, u32 rgba) noexcept;
    [[nodiscard]] std::span<const Vertex> vertices() const noexcept {return {vertices_.data(),quads_*4};}
    [[nodiscard]] std::span<const u16> indices() const noexcept {return {indices_.data(),quads_*6};}
private:
    Rect viewport_{};
    std::array<Vertex,max_quads*4> vertices_{};
    std::array<u16,max_quads*6> indices_{};
    std::size_t quads_{};
};
// Generic glyph-key-to-atlas-slot LRU; rasterization/font supply is separate.
class GlyphLru final {
public:
    static constexpr std::size_t capacity=64;
    Result<u32> touch(u32 glyph) noexcept;
    void clear() noexcept;
private:
    struct Slot{u32 glyph{};u64 stamp{};bool used{};};
    std::array<Slot,capacity> slots_{};
    u64 tick_{};
};
enum class UiAction : u8 { show_panel, hide_panel, set_value };
class UiStore final {
public:
    Status dispatch(UiAction,float=0) noexcept;
    [[nodiscard]] UiDisplayModel model() const noexcept {return model_;}
private: UiDisplayModel model_{};
};
} // namespace kritika::ui
