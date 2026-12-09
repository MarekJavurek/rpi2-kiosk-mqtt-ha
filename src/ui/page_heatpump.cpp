// Page 3: heat pump efficiency, electric input versus heat output, temperatures.

#include <cmath>

#include "common.h"
#include "ui.h"

namespace ui {

namespace {

struct Bar {
    lv_obj_t* bar = nullptr;
    lv_obj_t* value = nullptr;
};

struct State {
    Ring cop_ring;
    lv_obj_t* cop_value = nullptr;
    lv_obj_t* cop_hint = nullptr;
    Bar input, output;
    lv_obj_t* free_heat = nullptr;
    Stat outdoor, flow, ret, dhw;
    Stat energy_in, energy_out, cop_today;
    double cop_max = 6;
    double max_heat_w = 12000;
};

uint32_t cop_color(double cop) {
    if (cop < 2.0) return color::Warn;
    if (cop < 3.0) return color::Solar;
    return color::Battery;
}

Bar make_bar(lv_obj_t* parent, int x, int y, int w, const char* caption, uint32_t color_hex) {
    Bar bar;
    lv_obj_t* title = text(parent, caption, 14, color::TextDim);
    lv_obj_set_pos(title, x, y);

    bar.value = text(parent, "--", 24, color::Text);
    lv_obj_align(bar.value, LV_ALIGN_TOP_RIGHT, -x, y - dp(8));

    bar.bar = lv_bar_create(parent);
    lv_obj_remove_style_all(bar.bar);
    lv_obj_set_pos(bar.bar, x, y + dp(30));
    lv_obj_set_size(bar.bar, w, dp(16));
    lv_bar_set_range(bar.bar, 0, 1000);
    lv_obj_set_style_radius(bar.bar, dp(8), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(bar.bar, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(bar.bar, col(color::Track), LV_PART_MAIN);
    lv_obj_set_style_radius(bar.bar, dp(8), LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(bar.bar, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(bar.bar, col(color_hex), LV_PART_INDICATOR);
    return bar;
}

void set_bar(Bar& bar, std::optional<double> watts, double max_w) {
    if (!watts) {
        set_text(bar.value, "--");
        lv_bar_set_value(bar.bar, 0, LV_ANIM_OFF);
        return;
    }
    const Quantity q = fmt_power(*watts);
    set_text(bar.value, q.value + " " + q.unit);
    const double fraction = std::fmin(1.0, std::fmax(0.0, *watts / max_w));
    lv_bar_set_value(bar.bar, static_cast<int32_t>(std::lround(fraction * 1000)), LV_ANIM_OFF);
}

void set_temperature(Stat& stat, const Data& data, const char* key) {
    if (auto v = data.opt(key)) {
        stat_set(stat, fmt_fixed(*v, 1), "°C");
    } else {
        stat_set(stat, "--", "");
    }
}

void update(State& s, const Data& data) {
    const auto input = data.opt("hp_power_in");
    const auto output = data.opt("hp_power_out");
    auto cop = data.opt("hp_cop");
    const bool running = input && *input >= 10;
    if (!cop && running && output) cop = *output / *input;

    if (cop && running) {
        set_text(s.cop_value, fmt_fixed(*cop, 2));
        ring_set(s.cop_ring, *cop / s.cop_max);
        ring_set_color(s.cop_ring, cop_color(*cop));
        set_text(s.cop_hint, "1 kWh of electricity\nbecomes " + fmt_fixed(*cop, 1) + " kWh of heat");
    } else {
        set_text(s.cop_value, input ? "OFF" : "--");
        ring_set(s.cop_ring, 0);
        set_text(s.cop_hint, input ? "Heat pump is idle" : "");
    }

    set_bar(s.input, input, s.max_heat_w);
    set_bar(s.output, output, s.max_heat_w);

    if (running && output && *output > *input) {
        const Quantity q = fmt_power(*output - *input);
        const double share = (*output - *input) / *output * 100.0;
        set_text(s.free_heat, q.value + " " + q.unit + " of that heat comes free from the outdoor air (" +
                                  fmt_fixed(share, 0) + "%)");
    } else {
        set_text(s.free_heat, "");
    }

    set_temperature(s.outdoor, data, "outdoor_temp");
    set_temperature(s.flow, data, "hp_flow_temp");
    set_temperature(s.ret, data, "hp_return_temp");
    set_temperature(s.dhw, data, "dhw_temp");

    const auto energy_in = data.opt("hp_energy_in_today");
    const auto energy_out = data.opt("hp_energy_out_today");
    if (energy_in) {
        stat_set(s.energy_in, fmt_fixed(*energy_in, 1), "kWh");
    } else {
        stat_set(s.energy_in, "--", "");
    }
    if (energy_out) {
        stat_set(s.energy_out, fmt_fixed(*energy_out, 1), "kWh");
    } else {
        stat_set(s.energy_out, "--", "");
    }
    if (energy_in && energy_out && *energy_in > 0.05) {
        stat_set(s.cop_today, fmt_fixed(*energy_out / *energy_in, 2), "");
    } else {
        stat_set(s.cop_today, "--", "");
    }
}

}  // namespace

Page page_heatpump_create(const PageContext& context) {
    auto* s = new State();
    s->cop_max = context.config.cop_max;
    s->max_heat_w = context.config.hp_max_heat_w;
    lv_obj_t* parent = context.tile;

    const int margin = dp(22);
    const int gap = dp(14);
    const int top = dp(8);
    const int full_h = context.height - top - dp(6);

    // --- COP gauge ----------------------------------------------------------
    const int cop_w = dp(332);
    lv_obj_t* cop_card = card(parent, margin, top, cop_w, full_h);
    lv_obj_t* cop_title = text(cop_card, "EFFICIENCY", 12, color::TextDim);
    lv_obj_set_style_text_letter_space(cop_title, dp(2), 0);
    lv_obj_set_pos(cop_title, dp(18), dp(14));

    const int ring_d = dp(232);
    lv_obj_t* holder = plain(cop_card);
    lv_obj_set_size(holder, ring_d + dp(24), ring_d + dp(24));
    lv_obj_align(holder, LV_ALIGN_TOP_MID, 0, dp(64));
    s->cop_ring = ring_create(holder, ring_d, dp(18), color::Battery, 135, 270, true);
    s->cop_value = text(holder, "--", 48, color::Text);
    lv_obj_align(s->cop_value, LV_ALIGN_CENTER, 0, -dp(6));
    lv_obj_t* cop_caption = text(holder, "COP", 16, color::TextDim);
    lv_obj_set_style_text_letter_space(cop_caption, dp(3), 0);
    lv_obj_align(cop_caption, LV_ALIGN_CENTER, 0, dp(36));

    s->cop_hint = text(cop_card, "", 16, color::TextDim);
    lv_obj_set_style_text_align(s->cop_hint, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_line_space(s->cop_hint, dp(5), 0);
    lv_obj_set_width(s->cop_hint, cop_w - 2 * dp(18));
    lv_obj_align(s->cop_hint, LV_ALIGN_BOTTOM_MID, 0, -dp(30));

    // --- Electric input versus heat output ---------------------------------
    const int right_x = margin + cop_w + gap;
    const int right_w = context.width - margin - right_x;
    const int power_h = dp(214);
    lv_obj_t* power = card(parent, right_x, top, right_w, power_h);
    lv_obj_t* power_title = text(power, "POWER", 12, color::TextDim);
    lv_obj_set_style_text_letter_space(power_title, dp(2), 0);
    lv_obj_set_pos(power_title, dp(18), dp(14));

    const int bar_x = dp(22);
    const int bar_w = right_w - 2 * bar_x;
    s->input = make_bar(power, bar_x, dp(48), bar_w, "Electricity in", color::Grid);
    s->output = make_bar(power, bar_x, dp(110), bar_w, "Heat out", color::Heat);
    s->free_heat = text(power, "", 14, color::TextDim);
    lv_obj_set_pos(s->free_heat, bar_x, dp(178));

    // --- Temperatures -------------------------------------------------------
    const int temps_y = top + power_h + gap;
    const int temps_h = (full_h - power_h - 2 * gap) / 2;
    const int tile_w = (right_w - 3 * gap) / 4;
    const int last_w = right_w - 3 * (tile_w + gap);
    s->outdoor = stat_create(parent, right_x, temps_y, tile_w, temps_h, "OUTDOOR", color::Home, 36);
    s->flow = stat_create(parent, right_x + (tile_w + gap), temps_y, tile_w, temps_h, "FLOW", color::Heat, 36);
    s->ret = stat_create(parent, right_x + 2 * (tile_w + gap), temps_y, tile_w, temps_h, "RETURN", color::Solar, 36);
    s->dhw = stat_create(parent, right_x + 3 * (tile_w + gap), temps_y, last_w, temps_h, "HOT WATER", color::Warn, 36);

    // --- Today -------------------------------------------------------------
    const int today_y = temps_y + temps_h + gap;
    const int today_h = top + full_h - today_y;
    const int third_w = (right_w - 2 * gap) / 3;
    s->energy_in = stat_create(parent, right_x, today_y, third_w, today_h, "USED TODAY", color::Grid, 36);
    s->energy_out =
        stat_create(parent, right_x + third_w + gap, today_y, third_w, today_h, "HEAT TODAY", color::Heat, 36);
    s->cop_today = stat_create(parent, right_x + 2 * (third_w + gap), today_y, right_w - 2 * (third_w + gap), today_h,
                               "COP TODAY", color::Battery, 36);

    Page page;
    page.title = "HEAT PUMP";
    page.update = [s](const Data& data) { update(*s, data); };
    return page;
}

}  // namespace ui
