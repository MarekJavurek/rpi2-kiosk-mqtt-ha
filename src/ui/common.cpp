#include "common.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>

namespace ui {

namespace {

double g_scale = 1.0;

struct FontEntry {
    int px;
    const lv_font_t* font;
};
const FontEntry kFonts[] = {
    {10, &lv_font_montserrat_10}, {12, &lv_font_montserrat_12}, {14, &lv_font_montserrat_14},
    {16, &lv_font_montserrat_16}, {18, &lv_font_montserrat_18}, {20, &lv_font_montserrat_20},
    {22, &lv_font_montserrat_22}, {24, &lv_font_montserrat_24}, {28, &lv_font_montserrat_28},
    {32, &lv_font_montserrat_32}, {36, &lv_font_montserrat_36}, {40, &lv_font_montserrat_40},
    {48, &lv_font_montserrat_48},
};

}  // namespace

void theme_init(int32_t width, int32_t height) {
    g_scale = std::min(width / 1024.0, height / 600.0);
    if (g_scale < 0.4) g_scale = 0.4;
}

int dp(int px) {
    int scaled = static_cast<int>(std::lround(px * g_scale));
    return (px != 0 && scaled == 0) ? (px > 0 ? 1 : -1) : scaled;
}

const lv_font_t* font(int px) {
    const double wanted = px * g_scale;
    const FontEntry* best = &kFonts[0];
    for (const FontEntry& entry : kFonts) {
        if (std::fabs(entry.px - wanted) < std::fabs(best->px - wanted)) best = &entry;
    }
    return best->font;
}

lv_obj_t* plain(lv_obj_t* parent) {
    lv_obj_t* obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_scrollable(obj, false);
    lv_obj_set_clickable(obj, false);
    return obj;
}

lv_obj_t* card(lv_obj_t* parent, int x, int y, int w, int h) {
    lv_obj_t* obj = plain(parent);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, w, h);
    lv_obj_set_style_radius(obj, dp(18), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(obj, col(color::CardTop), 0);
    lv_obj_set_style_bg_grad_color(obj, col(color::CardBottom), 0);
    lv_obj_set_style_bg_grad_dir(obj, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_border_width(obj, 1, 0);
    lv_obj_set_style_border_color(obj, col(color::CardBorder), 0);
    return obj;
}

lv_obj_t* text(lv_obj_t* parent, const char* content, int px, uint32_t color_hex) {
    lv_obj_t* label = lv_label_create(parent);
    lv_obj_remove_style_all(label);
    lv_obj_set_style_text_font(label, font(px), 0);
    lv_obj_set_style_text_color(label, col(color_hex), 0);
    lv_label_set_text(label, content);
    return label;
}

void set_text(lv_obj_t* label, const std::string& content) {
    const char* current = lv_label_get_text(label);
    if (!current || content != current) lv_label_set_text(label, content.c_str());
}

std::string fmt_fixed(double value, int decimals) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%.*f", decimals, value);
    // Avoid "-0.0".
    if (std::strtod(buffer, nullptr) == 0.0 && buffer[0] == '-') return std::string(buffer + 1);
    return buffer;
}

Quantity fmt_power(double watts) {
    const double magnitude = std::fabs(watts);
    if (magnitude >= 1000) return {fmt_fixed(watts / 1000.0, magnitude >= 10000 ? 1 : 2), "kW"};
    return {fmt_fixed(watts, 0), "W"};
}

namespace {

lv_obj_t* make_arc(lv_obj_t* parent, int diameter, int width, int start_angle, int sweep) {
    lv_obj_t* arc = lv_arc_create(parent);
    lv_obj_remove_style_all(arc);
    lv_obj_set_clickable(arc, false);
    lv_obj_set_size(arc, diameter, diameter);
    lv_obj_center(arc);
    lv_arc_set_rotation(arc, start_angle);
    lv_arc_set_bg_angles(arc, 0, sweep);
    lv_arc_set_range(arc, 0, 1000);
    lv_arc_set_value(arc, 0);
    for (lv_style_selector_t part : {static_cast<lv_style_selector_t>(LV_PART_MAIN),
                                     static_cast<lv_style_selector_t>(LV_PART_INDICATOR)}) {
        lv_obj_set_style_arc_width(arc, width, part);
        lv_obj_set_style_arc_rounded(arc, true, part);
        lv_obj_set_style_arc_opa(arc, LV_OPA_COVER, part);
    }
    return arc;
}

}  // namespace

Ring ring_create(lv_obj_t* parent, int diameter, int width, uint32_t color_hex, int start_angle, int sweep,
                 bool glow) {
    Ring ring;
    if (glow) {
        // A wider, mostly transparent copy of the indicator reads as a glow
        // and is far cheaper to render than a real blur.
        const int spread = std::max(2, width / 2);
        ring.glow = make_arc(parent, diameter + 2 * spread, width + 2 * spread, start_angle, sweep);
        lv_obj_set_style_arc_opa(ring.glow, LV_OPA_TRANSP, LV_PART_MAIN);
        lv_obj_set_style_arc_opa(ring.glow, LV_OPA_20, LV_PART_INDICATOR);
        lv_obj_set_style_arc_color(ring.glow, col(color_hex), LV_PART_INDICATOR);
    }
    ring.arc = make_arc(parent, diameter, width, start_angle, sweep);
    lv_obj_set_style_arc_color(ring.arc, col(color::Track), LV_PART_MAIN);
    lv_obj_set_style_arc_color(ring.arc, col(color_hex), LV_PART_INDICATOR);
    return ring;
}

void ring_set(Ring& ring, double fraction) {
    if (!(fraction >= 0)) fraction = 0;  // also catches NaN
    if (fraction > 1) fraction = 1;
    const int value = static_cast<int>(std::lround(fraction * 1000));
    if (lv_arc_get_value(ring.arc) != value) {
        lv_arc_set_value(ring.arc, value);
        if (ring.glow) lv_arc_set_value(ring.glow, value);
    }
}

void ring_set_color(Ring& ring, uint32_t color_hex) {
    lv_obj_set_style_arc_color(ring.arc, col(color_hex), LV_PART_INDICATOR);
    if (ring.glow) lv_obj_set_style_arc_color(ring.glow, col(color_hex), LV_PART_INDICATOR);
}

Stat stat_create(lv_obj_t* parent, int x, int y, int w, int h, const char* caption, uint32_t accent_hex,
                 int value_px) {
    Stat stat;
    stat.root = card(parent, x, y, w, h);

    lv_obj_t* accent = plain(stat.root);
    lv_obj_set_size(accent, dp(4), h - 2 * dp(16));
    lv_obj_set_pos(accent, dp(14), dp(16));
    lv_obj_set_style_radius(accent, dp(2), 0);
    lv_obj_set_style_bg_opa(accent, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(accent, col(accent_hex), 0);

    lv_obj_t* title = text(stat.root, caption, 12, color::TextDim);
    lv_obj_set_style_text_letter_space(title, dp(1), 0);
    lv_obj_set_pos(title, dp(30), dp(13));

    stat.value = text(stat.root, "--", value_px, color::Text);
    lv_obj_align(stat.value, LV_ALIGN_BOTTOM_LEFT, dp(30), -dp(11));
    stat.unit = text(stat.root, "", 14, color::TextDim);
    return stat;
}

void stat_set(Stat& stat, const std::string& value, const std::string& unit) {
    set_text(stat.value, value);
    set_text(stat.unit, unit);
    lv_obj_update_layout(stat.value);
    lv_obj_align_to(stat.unit, stat.value, LV_ALIGN_OUT_RIGHT_BOTTOM, dp(6), -dp(3));
}

}  // namespace ui
