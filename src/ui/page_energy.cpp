// Page 2: battery and solar gauges, daily totals and a rolling power chart.

#include <algorithm>
#include <cmath>
#include <vector>

#include "common.h"
#include "demo_source.h"
#include "ui.h"

namespace ui {

namespace {

constexpr int kSampleSeconds = 30;

struct State {
    Ring battery_ring, solar_ring;
    lv_obj_t* battery_value = nullptr;
    lv_obj_t* battery_state = nullptr;
    lv_obj_t* battery_power = nullptr;
    lv_obj_t* solar_value = nullptr;
    lv_obj_t* solar_unit = nullptr;
    lv_obj_t* solar_share = nullptr;
    Stat solar_today, grid_import, grid_export;

    lv_obj_t* chart = nullptr;
    lv_chart_series_t* solar_series = nullptr;
    lv_chart_series_t* home_series = nullptr;
    lv_obj_t* chart_max = nullptr;
    std::vector<int32_t> solar_history, home_history;
    int points = 120;
    int32_t chart_top = 0;

    double pv_peak_w = 10000;
    double last_pv = NAN;
    double last_home = NAN;
};

uint32_t soc_color(double soc) {
    if (soc < 15) return color::Warn;
    if (soc < 35) return color::Solar;
    return color::Battery;
}

/// Round the chart ceiling up to a tidy value (1, 2, 3, 4, 5, 6, 8, 10 kW ...).
int32_t tidy_ceiling(double watts) {
    static const double steps[] = {1000, 2000, 3000, 4000, 5000, 6000, 8000, 10000, 12000, 15000, 20000, 30000, 50000};
    for (double step : steps) {
        if (watts <= step) return static_cast<int32_t>(step);
    }
    return static_cast<int32_t>(std::ceil(watts / 10000.0) * 10000);
}

void rescale_chart(State& s) {
    int32_t peak = 500;
    for (int32_t v : s.solar_history) peak = std::max(peak, v);
    for (int32_t v : s.home_history) peak = std::max(peak, v);
    const int32_t top = tidy_ceiling(peak * 1.08);
    if (top == s.chart_top) return;
    s.chart_top = top;
    lv_chart_set_axis_range(s.chart, LV_CHART_AXIS_PRIMARY_Y, 0, top);
    set_text(s.chart_max, fmt_fixed(top / 1000.0, 0) + " kW");
}

void push_sample(State& s, double solar_w, double home_w) {
    const int32_t solar = static_cast<int32_t>(std::lround(std::max(0.0, solar_w)));
    const int32_t home = static_cast<int32_t>(std::lround(std::max(0.0, home_w)));
    s.solar_history.push_back(solar);
    s.home_history.push_back(home);
    if (static_cast<int>(s.solar_history.size()) > s.points) {
        s.solar_history.erase(s.solar_history.begin());
        s.home_history.erase(s.home_history.begin());
    }
    lv_chart_set_next_value(s.chart, s.solar_series, solar);
    lv_chart_set_next_value(s.chart, s.home_series, home);
    rescale_chart(s);
}

void sample_timer(lv_timer_t* timer) {
    auto* s = static_cast<State*>(lv_timer_get_user_data(timer));
    if (std::isnan(s->last_pv) && std::isnan(s->last_home)) return;
    push_sample(*s, std::isnan(s->last_pv) ? 0 : s->last_pv, std::isnan(s->last_home) ? 0 : s->last_home);
}

void update(State& s, const Data& data) {
    const auto soc = data.opt("battery_soc");
    const auto battery = data.opt("battery_power");
    const auto pv = data.opt("pv_power");

    if (soc) {
        set_text(s.battery_value, fmt_fixed(*soc, 0) + "%");
        ring_set(s.battery_ring, *soc / 100.0);
        ring_set_color(s.battery_ring, soc_color(*soc));
    } else {
        set_text(s.battery_value, "--");
        ring_set(s.battery_ring, 0);
    }
    if (battery) {
        const bool idle = std::fabs(*battery) < 10;
        const Quantity q = fmt_power(std::fabs(*battery));
        set_text(s.battery_state, idle ? "IDLE" : (*battery > 0 ? "CHARGING" : "DISCHARGING"));
        lv_obj_set_style_text_color(s.battery_state,
                                    col(idle ? color::TextDim : (*battery > 0 ? color::Battery : color::Solar)), 0);
        set_text(s.battery_power, idle ? "" : q.value + " " + q.unit);
    } else {
        set_text(s.battery_state, "");
        set_text(s.battery_power, "");
    }

    if (pv) {
        const Quantity q = fmt_power(*pv);
        set_text(s.solar_value, q.value);
        set_text(s.solar_unit, q.unit);
        ring_set(s.solar_ring, *pv / s.pv_peak_w);
        set_text(s.solar_share, fmt_fixed(std::fmin(999.0, *pv / s.pv_peak_w * 100), 0) + "% of " +
                                    fmt_fixed(s.pv_peak_w / 1000.0, 1) + " kWp");
    } else {
        set_text(s.solar_value, "--");
        set_text(s.solar_unit, "");
        set_text(s.solar_share, "");
        ring_set(s.solar_ring, 0);
    }

    auto energy = [&](Stat& stat, const char* key) {
        if (auto v = data.opt(key)) {
            stat_set(stat, fmt_fixed(*v, 1), "kWh");
        } else {
            stat_set(stat, "--", "");
        }
    };
    energy(s.solar_today, "pv_energy_today");
    energy(s.grid_import, "grid_import_today");
    energy(s.grid_export, "grid_export_today");

    s.last_pv = pv ? *pv : NAN;
    s.last_home = data.has("house_power") ? data.get("house_power") : NAN;
}

/// Card with a 270 degree gauge; returns the card so callers can add labels.
lv_obj_t* gauge_card(lv_obj_t* parent, int x, int y, int w, int h, const char* caption, uint32_t color_hex,
                     Ring& ring, int diameter) {
    lv_obj_t* box = card(parent, x, y, w, h);
    lv_obj_t* title = text(box, caption, 12, color::TextDim);
    lv_obj_set_style_text_letter_space(title, dp(2), 0);
    lv_obj_set_pos(title, dp(18), dp(14));

    lv_obj_t* holder = plain(box);
    lv_obj_set_size(holder, diameter + dp(20), diameter + dp(20));
    lv_obj_align(holder, LV_ALIGN_CENTER, 0, dp(14));
    ring = ring_create(holder, diameter, dp(15), color_hex, 135, 270, true);
    return holder;
}

void legend(lv_obj_t* parent, const char* name, uint32_t color_hex, int right_offset) {
    lv_obj_t* label = text(parent, name, 12, color::TextDim);
    lv_obj_set_style_text_letter_space(label, dp(1), 0);
    lv_obj_align(label, LV_ALIGN_TOP_RIGHT, -right_offset, dp(14));
    lv_obj_t* swatch = plain(parent);
    lv_obj_set_size(swatch, dp(14), dp(4));
    lv_obj_set_style_radius(swatch, dp(2), 0);
    lv_obj_set_style_bg_opa(swatch, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(swatch, col(color_hex), 0);
    lv_obj_align_to(swatch, label, LV_ALIGN_OUT_LEFT_MID, -dp(7), 0);
}

}  // namespace

Page page_energy_create(const PageContext& context) {
    auto* s = new State();
    s->pv_peak_w = context.config.pv_peak_w;
    s->points = std::max(10, context.config.chart_minutes * 60 / kSampleSeconds);
    lv_obj_t* parent = context.tile;

    const int margin = dp(22);
    const int gap = dp(14);
    const int top = dp(8);
    const int row_h = dp(258);
    const int gauge_w = dp(292);
    const int ring_d = dp(176);

    // --- Battery gauge ------------------------------------------------------
    lv_obj_t* battery = gauge_card(parent, margin, top, gauge_w, row_h, "BATTERY", color::Battery, s->battery_ring, ring_d);
    s->battery_value = text(battery, "--", 48, color::Text);
    lv_obj_align(s->battery_value, LV_ALIGN_CENTER, 0, -dp(8));
    s->battery_state = text(battery, "", 12, color::TextDim);
    lv_obj_set_style_text_letter_space(s->battery_state, dp(1), 0);
    lv_obj_align(s->battery_state, LV_ALIGN_CENTER, 0, dp(30));
    s->battery_power = text(battery, "", 16, color::Text);
    lv_obj_align(s->battery_power, LV_ALIGN_BOTTOM_MID, 0, -dp(4));

    // --- Solar gauge --------------------------------------------------------
    lv_obj_t* solar =
        gauge_card(parent, margin + gauge_w + gap, top, gauge_w, row_h, "SOLAR", color::Solar, s->solar_ring, ring_d);
    s->solar_value = text(solar, "--", 48, color::Text);
    lv_obj_align(s->solar_value, LV_ALIGN_CENTER, 0, -dp(8));
    s->solar_unit = text(solar, "", 16, color::TextDim);
    lv_obj_align(s->solar_unit, LV_ALIGN_CENTER, 0, dp(30));
    s->solar_share = text(solar, "", 14, color::TextDim);
    lv_obj_align(s->solar_share, LV_ALIGN_BOTTOM_MID, 0, -dp(4));

    // --- Daily totals -------------------------------------------------------
    const int stats_x = margin + 2 * (gauge_w + gap);
    const int stats_w = context.width - margin - stats_x;
    const int stat_h = (row_h - 2 * gap) / 3;
    s->solar_today = stat_create(parent, stats_x, top, stats_w, stat_h, "SOLAR TODAY", color::Solar);
    s->grid_import =
        stat_create(parent, stats_x, top + stat_h + gap, stats_w, stat_h, "GRID IMPORT TODAY", color::Grid);
    s->grid_export = stat_create(parent, stats_x, top + 2 * (stat_h + gap), stats_w, row_h - 2 * (stat_h + gap),
                                 "GRID EXPORT TODAY", color::Battery);

    // --- Rolling chart ------------------------------------------------------
    const int chart_y = top + row_h + gap;
    const int chart_h = context.height - chart_y - dp(6);
    lv_obj_t* box = card(parent, margin, chart_y, context.width - 2 * margin, chart_h);

    std::string caption = "LAST " + std::to_string(context.config.chart_minutes) + " MIN";
    lv_obj_t* title = text(box, caption.c_str(), 12, color::TextDim);
    lv_obj_set_style_text_letter_space(title, dp(2), 0);
    lv_obj_set_pos(title, dp(18), dp(14));
    legend(box, "HOME", color::Home, dp(18));
    legend(box, "SOLAR", color::Solar, dp(100));

    s->chart_max = text(box, "", 12, color::TextFaint);
    lv_obj_set_pos(s->chart_max, dp(18), dp(40));

    s->chart = lv_chart_create(box);
    lv_obj_remove_style_all(s->chart);
    lv_obj_set_clickable(s->chart, false);
    lv_obj_set_pos(s->chart, dp(18), dp(44));
    lv_obj_set_size(s->chart, context.width - 2 * margin - 2 * dp(18), chart_h - dp(44) - dp(30));
    lv_chart_set_type(s->chart, LV_CHART_TYPE_LINE);
    lv_chart_set_update_mode(s->chart, LV_CHART_UPDATE_MODE_SHIFT);
    lv_chart_set_point_count(s->chart, static_cast<uint32_t>(s->points));
    lv_chart_set_div_line_count(s->chart, 5, 0);
    lv_obj_set_style_line_color(s->chart, col(color::Track), LV_PART_MAIN);
    lv_obj_set_style_line_width(s->chart, 1, LV_PART_MAIN);
    lv_obj_set_style_line_width(s->chart, dp(3), LV_PART_ITEMS);
    lv_obj_set_style_line_rounded(s->chart, true, LV_PART_ITEMS);
    lv_obj_set_style_width(s->chart, 0, LV_PART_INDICATOR);
    lv_obj_set_style_height(s->chart, 0, LV_PART_INDICATOR);
    s->home_series = lv_chart_add_series(s->chart, col(color::Home), LV_CHART_AXIS_PRIMARY_Y);
    s->solar_series = lv_chart_add_series(s->chart, col(color::Solar), LV_CHART_AXIS_PRIMARY_Y);
    lv_chart_set_all_values(s->chart, s->home_series, LV_CHART_POINT_NONE);
    lv_chart_set_all_values(s->chart, s->solar_series, LV_CHART_POINT_NONE);
    rescale_chart(*s);

    std::string oldest = "-" + std::to_string(context.config.chart_minutes) + " MIN";
    lv_obj_t* axis_start = text(box, oldest.c_str(), 12, color::TextFaint);
    lv_obj_align(axis_start, LV_ALIGN_BOTTOM_LEFT, dp(18), -dp(9));
    lv_obj_t* axis_end = text(box, "NOW", 12, color::TextFaint);
    lv_obj_align(axis_end, LV_ALIGN_BOTTOM_RIGHT, -dp(18), -dp(9));

    if (context.config.demo) {
        // Start with a believable hour of history instead of an empty chart.
        for (int i = s->points - 1; i >= 0; --i) {
            const double minutes_ago = i * kSampleSeconds / 60.0;
            push_sample(*s, demo::pv_history(minutes_ago), demo::house_history(minutes_ago));
        }
    }
    lv_timer_create(sample_timer, kSampleSeconds * 1000, s);

    Page page;
    page.title = "SOLAR & BATTERY";
    page.update = [s](const Data& data) { update(*s, data); };
    return page;
}

}  // namespace ui
