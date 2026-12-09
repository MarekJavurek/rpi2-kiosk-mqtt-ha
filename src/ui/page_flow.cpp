// Page 1: live energy flow between solar, grid, home, battery and heat pump.

#include <algorithm>
#include <cmath>

#include "common.h"
#include "ui.h"

namespace ui {

namespace {

constexpr double kIdleWatts = 10;  // below this a flow is treated as zero
constexpr double kPi = 3.14159265358979323846;

struct Node {
    lv_obj_t* box = nullptr;
    Ring ring;
    lv_obj_t* icon = nullptr;
    lv_obj_t* value = nullptr;
    lv_obj_t* unit = nullptr;
    lv_obj_t* name = nullptr;
    int cx = 0;
    int cy = 0;
    int diameter = 0;
};

struct Flow {
    lv_obj_t* line = nullptr;
    lv_point_precise_t points[2];
    lv_obj_t* dots[3] = {nullptr, nullptr, nullptr};
    float ax = 0, ay = 0, bx = 0, by = 0;
    float phase = 0;
    float speed = 0;  // loops per second
    int direction = 0;  // +1: a -> b, -1: b -> a, 0: idle
    uint32_t color_hex = 0;
};

struct State {
    Node solar, grid, home, battery, heat;
    Flow solar_flow, grid_flow, home_flow, battery_flow, heat_flow;
    lv_obj_t* cop = nullptr;
    Stat self_powered, solar_today, home_today;
    double pv_peak_w = 10000;
};

// The built-in symbol font has no sun, so draw one.
void draw_sun(lv_event_t* event) {
    lv_obj_t* obj = static_cast<lv_obj_t*>(lv_event_get_target(event));
    lv_layer_t* layer = lv_event_get_layer(event);
    lv_area_t area;
    lv_obj_get_coords(obj, &area);
    const float cx = (area.x1 + area.x2) / 2.0f;
    const float cy = (area.y1 + area.y2) / 2.0f;
    const float size = static_cast<float>(lv_area_get_width(&area));
    const float core = size * 0.21f;

    lv_draw_rect_dsc_t disc;
    lv_draw_rect_dsc_init(&disc);
    disc.bg_color = col(color::Solar);
    disc.radius = LV_RADIUS_CIRCLE;
    lv_area_t disc_area = {static_cast<int32_t>(std::lround(cx - core)), static_cast<int32_t>(std::lround(cy - core)),
                           static_cast<int32_t>(std::lround(cx + core)), static_cast<int32_t>(std::lround(cy + core))};
    lv_draw_rect(layer, &disc, &disc_area);

    lv_draw_line_dsc_t ray;
    lv_draw_line_dsc_init(&ray);
    ray.color = col(color::Solar);
    ray.width = std::max(2, static_cast<int>(std::lround(size * 0.085f)));
    ray.round_start = 1;
    ray.round_end = 1;
    for (int i = 0; i < 8; ++i) {
        const float angle = static_cast<float>(i * kPi / 4.0);
        ray.p1.x = cx + std::cos(angle) * size * 0.34f;
        ray.p1.y = cy + std::sin(angle) * size * 0.34f;
        ray.p2.x = cx + std::cos(angle) * size * 0.47f;
        ray.p2.y = cy + std::sin(angle) * size * 0.47f;
        lv_draw_line(layer, &ray);
    }
}

Node make_node(lv_obj_t* parent, int cx, int cy, int diameter, uint32_t color_hex, const char* symbol,
               const char* name, bool name_above) {
    Node node;
    node.cx = cx;
    node.cy = cy;
    node.diameter = diameter;

    node.box = plain(parent);
    lv_obj_set_size(node.box, diameter, diameter);
    lv_obj_set_pos(node.box, cx - diameter / 2, cy - diameter / 2);
    lv_obj_set_style_radius(node.box, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(node.box, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(node.box, col(color::CardTop), 0);
    lv_obj_set_style_bg_grad_color(node.box, col(color::CardBottom), 0);
    lv_obj_set_style_bg_grad_dir(node.box, LV_GRAD_DIR_VER, 0);

    node.ring = ring_create(node.box, diameter, dp(6), color_hex, 270, 360, false);

    if (symbol) {
        node.icon = text(node.box, symbol, 20, color_hex);
    } else {
        node.icon = plain(node.box);
        lv_obj_set_size(node.icon, dp(30), dp(30));
        lv_obj_add_event_cb(node.icon, draw_sun, LV_EVENT_DRAW_MAIN, nullptr);
    }
    lv_obj_align(node.icon, LV_ALIGN_TOP_MID, 0, symbol ? dp(20) : dp(15));

    node.value = text(node.box, "--", 28, color::Text);
    lv_obj_align(node.value, LV_ALIGN_CENTER, 0, dp(7));
    node.unit = text(node.box, "", 14, color::TextDim);
    lv_obj_align(node.unit, LV_ALIGN_CENTER, 0, dp(33));

    node.name = text(parent, name, 12, color::TextDim);
    lv_obj_set_style_text_letter_space(node.name, dp(2), 0);
    if (name_above) {
        lv_obj_align_to(node.name, node.box, LV_ALIGN_OUT_TOP_MID, 0, -dp(7));
    } else {
        lv_obj_align_to(node.name, node.box, LV_ALIGN_OUT_BOTTOM_MID, 0, dp(7));
    }
    return node;
}

void set_node(Node& node, const std::string& value, const std::string& unit, double fraction) {
    set_text(node.value, value);
    set_text(node.unit, unit);
    ring_set(node.ring, fraction);
}

/// Line from the edge of node `a` towards point (bx, by).
void make_flow(Flow& flow, lv_obj_t* parent, float ax, float ay, float bx, float by, uint32_t color_hex) {
    flow.ax = ax;
    flow.ay = ay;
    flow.bx = bx;
    flow.by = by;
    flow.color_hex = color_hex;
    flow.points[0].x = ax;
    flow.points[0].y = ay;
    flow.points[1].x = bx;
    flow.points[1].y = by;

    flow.line = lv_line_create(parent);
    lv_obj_remove_style_all(flow.line);
    lv_line_set_points(flow.line, flow.points, 2);
    lv_obj_set_style_line_width(flow.line, dp(3), 0);
    lv_obj_set_style_line_rounded(flow.line, true, 0);
    lv_obj_set_style_line_color(flow.line, col(color::Track), 0);

    for (lv_obj_t*& dot : flow.dots) {
        dot = plain(parent);
        lv_obj_set_size(dot, dp(10), dp(10));
        lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(dot, col(color_hex), 0);
        lv_obj_set_style_bg_opa(dot, LV_OPA_TRANSP, 0);
        lv_obj_set_hidden(dot, true);
    }
}

/// `watts` > 0 flows a -> b, < 0 flows b -> a.
void set_flow(Flow& flow, double watts) {
    const int direction = std::fabs(watts) < kIdleWatts ? 0 : (watts > 0 ? 1 : -1);
    flow.speed = 0.25f + static_cast<float>(std::fmin(std::fabs(watts), 8000.0) / 8000.0) * 0.85f;
    if (direction == flow.direction) return;
    flow.direction = direction;
    lv_obj_set_style_line_color(flow.line,
                                direction ? lv_color_mix(col(flow.color_hex), col(color::Bg), 110) : col(color::Track), 0);
    for (lv_obj_t* dot : flow.dots) lv_obj_set_hidden(dot, direction == 0);
}

void animate_flow(Flow& flow, uint32_t elapsed_ms) {
    if (!flow.direction) return;
    flow.phase += flow.speed * elapsed_ms / 1000.0f;
    flow.phase -= std::floor(flow.phase);
    const int radius = dp(10) / 2;
    for (int i = 0; i < 3; ++i) {
        float t = flow.phase + i / 3.0f;
        t -= std::floor(t);
        const float along = flow.direction > 0 ? t : 1.0f - t;
        const float x = flow.ax + (flow.bx - flow.ax) * along;
        const float y = flow.ay + (flow.by - flow.ay) * along;
        lv_obj_set_pos(flow.dots[i], static_cast<int32_t>(std::lround(x)) - radius,
                       static_cast<int32_t>(std::lround(y)) - radius);
        // Fade in and out at the ends so dots do not pop.
        const float fade = std::sin(static_cast<float>(kPi) * t);
        lv_obj_set_style_bg_opa(flow.dots[i], static_cast<lv_opa_t>(std::lround(255.0f * std::fmin(1.0f, fade * 1.6f))), 0);
    }
}

const char* battery_symbol(double soc) {
    if (soc >= 87) return LV_SYMBOL_BATTERY_FULL;
    if (soc >= 62) return LV_SYMBOL_BATTERY_3;
    if (soc >= 37) return LV_SYMBOL_BATTERY_2;
    if (soc >= 12) return LV_SYMBOL_BATTERY_1;
    return LV_SYMBOL_BATTERY_EMPTY;
}

void update(State& s, const Data& data) {
    const auto pv = data.opt("pv_power");
    const auto grid = data.opt("grid_power");
    const auto house = data.opt("house_power");
    const auto battery = data.opt("battery_power");
    const auto soc = data.opt("battery_soc");
    const auto heat = data.opt("hp_power_in");

    if (pv) {
        const Quantity q = fmt_power(*pv);
        set_node(s.solar, q.value, q.unit, *pv / s.pv_peak_w);
    } else {
        set_node(s.solar, "--", "", 0);
    }

    if (grid) {
        const Quantity q = fmt_power(std::fabs(*grid));
        set_node(s.grid, q.value, q.unit, std::fabs(*grid) < kIdleWatts ? 0 : 1);
        set_text(s.grid.name, *grid > kIdleWatts ? "GRID IMPORT" : (*grid < -kIdleWatts ? "GRID EXPORT" : "GRID"));
    } else {
        set_node(s.grid, "--", "", 0);
        set_text(s.grid.name, "GRID");
    }
    lv_obj_align_to(s.grid.name, s.grid.box, LV_ALIGN_OUT_BOTTOM_MID, 0, dp(7));

    if (house) {
        const Quantity q = fmt_power(*house);
        set_node(s.home, q.value, q.unit, 1);
    } else {
        set_node(s.home, "--", "", 0);
    }

    if (soc) {
        std::string detail;
        if (battery && std::fabs(*battery) >= kIdleWatts) {
            const Quantity q = fmt_power(std::fabs(*battery));
            detail = std::string(*battery > 0 ? "+" : "-") + q.value + " " + q.unit;
        }
        set_node(s.battery, fmt_fixed(*soc, 0) + "%", detail, *soc / 100.0);
        set_text(s.battery.icon, battery_symbol(*soc));
    } else if (battery) {
        const Quantity q = fmt_power(std::fabs(*battery));
        set_node(s.battery, q.value, q.unit, 0);
    } else {
        set_node(s.battery, "--", "", 0);
    }

    if (heat) {
        const Quantity q = fmt_power(*heat);
        set_node(s.heat, q.value, q.unit, *heat < kIdleWatts ? 0 : 1);
    } else {
        set_node(s.heat, "--", "", 0);
    }
    auto cop = data.opt("hp_cop");
    if (!cop && heat && *heat >= kIdleWatts && data.has("hp_power_out")) cop = data.get("hp_power_out") / *heat;
    set_text(s.cop, cop && heat && *heat >= kIdleWatts ? "COP " + fmt_fixed(*cop, 1) : "");
    lv_obj_align_to(s.cop, s.heat.name, LV_ALIGN_OUT_BOTTOM_MID, 0, dp(3));

    set_flow(s.solar_flow, pv.value_or(0));
    set_flow(s.grid_flow, grid.value_or(0));
    set_flow(s.home_flow, -house.value_or(0));       // hub -> home
    set_flow(s.battery_flow, -battery.value_or(0));  // charging = hub -> battery
    set_flow(s.heat_flow, heat.value_or(0));         // home -> heat pump

    if (house && *house > 1 && grid) {
        const double imported = std::fmax(*grid, 0.0);
        const double share = std::fmin(1.0, std::fmax(0.0, 1.0 - imported / *house));
        stat_set(s.self_powered, fmt_fixed(share * 100, 0), "%");
    } else {
        stat_set(s.self_powered, "--", "");
    }
    if (auto v = data.opt("pv_energy_today")) {
        stat_set(s.solar_today, fmt_fixed(*v, 1), "kWh");
    } else {
        stat_set(s.solar_today, "--", "");
    }
    if (auto v = data.opt("house_energy_today")) {
        stat_set(s.home_today, fmt_fixed(*v, 1), "kWh");
    } else {
        stat_set(s.home_today, "--", "");
    }
}

}  // namespace

Page page_flow_create(const PageContext& context) {
    auto* s = new State();
    s->pv_peak_w = context.config.pv_peak_w;
    lv_obj_t* parent = context.tile;

    const int cx = context.width / 2;
    const int cy = context.height / 2 - dp(2);
    const int diameter = dp(126);
    const int small = dp(106);
    const int spread_x = dp(228);
    const int spread_y = dp(170);
    const float reach = diameter / 2.0f + dp(8);  // where a line leaves its node

    const int heat_x = cx + spread_x + dp(172);
    const int heat_y = cy + dp(138);

    // Lines first so the nodes are drawn on top of them.
    make_flow(s->solar_flow, parent, cx, cy - spread_y + reach, cx, cy, color::Solar);
    make_flow(s->grid_flow, parent, cx - spread_x + reach, cy, cx, cy, color::Grid);
    make_flow(s->home_flow, parent, cx + spread_x - reach, cy, cx, cy, color::Home);
    make_flow(s->battery_flow, parent, cx, cy + spread_y - reach, cx, cy, color::Battery);
    {
        // Home -> heat pump, trimmed to the edges of both circles.
        const float dx = static_cast<float>(heat_x - (cx + spread_x));
        const float dy = static_cast<float>(heat_y - cy);
        const float length = std::sqrt(dx * dx + dy * dy);
        const float ux = dx / length;
        const float uy = dy / length;
        const float small_reach = small / 2.0f + dp(8);
        make_flow(s->heat_flow, parent, cx + spread_x + ux * reach, cy + uy * reach, heat_x - ux * small_reach,
                  heat_y - uy * small_reach, color::Heat);
    }

    lv_obj_t* hub = plain(parent);
    lv_obj_set_size(hub, dp(18), dp(18));
    lv_obj_set_pos(hub, cx - dp(9), cy - dp(9));
    lv_obj_set_style_radius(hub, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(hub, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(hub, col(color::Bg), 0);
    lv_obj_set_style_border_width(hub, dp(3), 0);
    lv_obj_set_style_border_color(hub, col(color::CardBorder), 0);

    s->solar = make_node(parent, cx, cy - spread_y, diameter, color::Solar, nullptr, "SOLAR", true);
    s->grid = make_node(parent, cx - spread_x, cy, diameter, color::Grid, LV_SYMBOL_CHARGE, "GRID", false);
    s->home = make_node(parent, cx + spread_x, cy, diameter, color::Home, LV_SYMBOL_HOME, "HOME", false);
    s->battery = make_node(parent, cx, cy + spread_y, diameter, color::Battery, LV_SYMBOL_BATTERY_3, "BATTERY", false);
    s->heat = make_node(parent, heat_x, heat_y, small, color::Heat, LV_SYMBOL_REFRESH, "HEAT PUMP", false);
    // The smaller node needs tighter text.
    lv_obj_set_style_text_font(s->heat.value, font(24), 0);
    lv_obj_align(s->heat.icon, LV_ALIGN_TOP_MID, 0, dp(15));
    lv_obj_align(s->heat.value, LV_ALIGN_CENTER, 0, dp(5));
    lv_obj_align(s->heat.unit, LV_ALIGN_CENTER, 0, dp(27));

    s->cop = text(parent, "", 14, color::Heat);
    lv_obj_align_to(s->cop, s->heat.name, LV_ALIGN_OUT_BOTTOM_MID, 0, dp(3));

    const int margin = dp(22);
    const int stat_w = dp(196);
    const int stat_h = dp(76);
    s->self_powered = stat_create(parent, margin, dp(14), stat_w, stat_h, "SELF-POWERED", color::Battery);
    s->solar_today =
        stat_create(parent, margin, context.height - stat_h - dp(12), stat_w, stat_h, "SOLAR TODAY", color::Solar);
    s->home_today =
        stat_create(parent, context.width - margin - stat_w, dp(14), stat_w, stat_h, "HOME TODAY", color::Home);

    Page page;
    page.title = "ENERGY FLOW";
    page.update = [s](const Data& data) { update(*s, data); };
    page.animate = [s](uint32_t elapsed_ms) {
        animate_flow(s->solar_flow, elapsed_ms);
        animate_flow(s->grid_flow, elapsed_ms);
        animate_flow(s->home_flow, elapsed_ms);
        animate_flow(s->battery_flow, elapsed_ms);
        animate_flow(s->heat_flow, elapsed_ms);
    };
    return page;
}

}  // namespace ui
