#pragma once

#include <lvgl/lvgl.h>

#include <cstdint>
#include <string>

/// Shared look and small building blocks for all pages.
namespace ui {

namespace color {
constexpr uint32_t Bg = 0x080C12;
constexpr uint32_t CardTop = 0x172130;
constexpr uint32_t CardBottom = 0x10171F;
constexpr uint32_t CardBorder = 0x223044;
constexpr uint32_t Track = 0x1E2A3A;
constexpr uint32_t Text = 0xE8EEF5;
constexpr uint32_t TextDim = 0x8D9AAC;
constexpr uint32_t TextFaint = 0x5A6779;
constexpr uint32_t Solar = 0xFFC53D;
constexpr uint32_t Battery = 0x3DDC97;
constexpr uint32_t Grid = 0xA78BFA;
constexpr uint32_t Home = 0x38BDF8;
constexpr uint32_t Heat = 0xFF7A59;
constexpr uint32_t Warn = 0xF87171;
}  // namespace color

/// The layout is designed for 1024x600 and scaled to the real panel.
void theme_init(int32_t width, int32_t height);
int dp(int px);
const lv_font_t* font(int px);
inline lv_color_t col(uint32_t hex) { return lv_color_hex(hex); }

/// Style-less, non-scrolling container.
lv_obj_t* plain(lv_obj_t* parent);
lv_obj_t* card(lv_obj_t* parent, int x, int y, int w, int h);
lv_obj_t* text(lv_obj_t* parent, const char* content, int px, uint32_t color_hex);
/// Update a label only when the text changed (avoids needless redraws).
void set_text(lv_obj_t* label, const std::string& content);

struct Quantity {
    std::string value;
    std::string unit;
};
/// 850 -> "850" "W", 4250 -> "4.25" "kW".
Quantity fmt_power(double watts);
std::string fmt_fixed(double value, int decimals);

/// Circular gauge: dim track, coloured indicator and a soft glow underneath.
struct Ring {
    lv_obj_t* glow = nullptr;
    lv_obj_t* arc = nullptr;
};
Ring ring_create(lv_obj_t* parent, int diameter, int width, uint32_t color_hex, int start_angle, int sweep,
                 bool glow);
void ring_set(Ring& ring, double fraction);
void ring_set_color(Ring& ring, uint32_t color_hex);

/// Small card with a caption, a value and a unit.
struct Stat {
    lv_obj_t* root = nullptr;
    lv_obj_t* value = nullptr;
    lv_obj_t* unit = nullptr;
};
Stat stat_create(lv_obj_t* parent, int x, int y, int w, int h, const char* caption, uint32_t accent_hex,
                 int value_px = 26);
void stat_set(Stat& stat, const std::string& value, const std::string& unit);

}  // namespace ui
