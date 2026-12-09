#include "ui.h"

#include <ctime>
#include <vector>

#include "common.h"
#include "demo_source.h"

namespace ui {

namespace {

struct Ui {
    DataStore* store = nullptr;
    Config config;
    std::function<void(int)> on_page_changed;

    lv_obj_t* title = nullptr;
    lv_obj_t* clock = nullptr;
    lv_obj_t* outdoor = nullptr;
    lv_obj_t* link = nullptr;
    lv_obj_t* tileview = nullptr;

    std::vector<Page> pages;
    std::vector<lv_obj_t*> tiles;
    std::vector<lv_obj_t*> dots;
    int current = 0;  // 0-based

    uint64_t seen_version = ~0ull;
    uint32_t last_animate_ms = 0;
    uint32_t demo_start_ms = 0;
};

Ui* g_ui = nullptr;

void show_page_state(int index) {
    Ui& u = *g_ui;
    u.current = index;
    set_text(u.title, u.pages[index].title);
    for (size_t i = 0; i < u.dots.size(); ++i) {
        const bool active = static_cast<int>(i) == index;
        lv_obj_set_width(u.dots[i], active ? dp(22) : dp(8));
        lv_obj_set_style_bg_color(u.dots[i], col(active ? color::Text : color::TextFaint), 0);
    }
    if (u.on_page_changed) u.on_page_changed(index + 1);
}

void on_tile_changed(lv_event_t*) {
    Ui& u = *g_ui;
    lv_obj_t* active = lv_tileview_get_tile_active(u.tileview);
    for (size_t i = 0; i < u.tiles.size(); ++i) {
        if (u.tiles[i] == active && static_cast<int>(i) != u.current) show_page_state(static_cast<int>(i));
    }
}

void refresh_status(const Data& data) {
    Ui& u = *g_ui;
    if (auto t = data.opt("outdoor_temp")) {
        set_text(u.outdoor, fmt_fixed(*t, 1) + " °C");
    } else {
        set_text(u.outdoor, "");
    }

    switch (data.link) {
        case LinkState::Online:
            set_text(u.link, LV_SYMBOL_WIFI);
            lv_obj_set_style_text_color(u.link, col(color::Battery), 0);
            break;
        case LinkState::Demo:
            set_text(u.link, "DEMO");
            lv_obj_set_style_text_color(u.link, col(color::Solar), 0);
            break;
        case LinkState::Connecting:
            set_text(u.link, LV_SYMBOL_REFRESH);
            lv_obj_set_style_text_color(u.link, col(color::TextDim), 0);
            break;
        case LinkState::Offline:
            set_text(u.link, LV_SYMBOL_WARNING " MQTT");
            lv_obj_set_style_text_color(u.link, col(color::Warn), 0);
            break;
        case LinkState::Disabled:
            set_text(u.link, "");
            break;
    }
}

void data_timer(lv_timer_t*) {
    Ui& u = *g_ui;
    if (auto requested = u.store->take_page_request()) set_page(*requested, true);

    const uint64_t version = u.store->version();
    if (version == u.seen_version) return;
    u.seen_version = version;

    const Data data = u.store->snapshot();
    refresh_status(data);
    for (Page& page : u.pages) {
        if (page.update) page.update(data);
    }
}

void clock_timer(lv_timer_t*) {
    std::time_t now = std::time(nullptr);
    std::tm local{};
    localtime_r(&now, &local);
    char buffer[16];
    std::strftime(buffer, sizeof(buffer), "%H:%M", &local);
    set_text(g_ui->clock, buffer);
}

void animate_timer(lv_timer_t*) {
    Ui& u = *g_ui;
    const uint32_t now = lv_tick_get();
    const uint32_t elapsed = now - u.last_animate_ms;
    u.last_animate_ms = now;
    Page& page = u.pages[u.current];
    if (page.animate) page.animate(elapsed > 200 ? 200 : elapsed);
}

void demo_timer(lv_timer_t*) {
    Ui& u = *g_ui;
    demo::fill(*u.store, (lv_tick_get() - u.demo_start_ms) / 1000.0);
}

}  // namespace

void create(DataStore& store, const Config& config, std::function<void(int)> on_page_changed) {
    g_ui = new Ui();
    Ui& u = *g_ui;
    u.store = &store;
    u.config = config;

    lv_display_t* display = lv_display_get_default();
    const int width = lv_display_get_horizontal_resolution(display);
    const int height = lv_display_get_vertical_resolution(display);
    theme_init(width, height);

    lv_obj_t* screen = lv_screen_active();
    lv_obj_remove_style_all(screen);
    lv_obj_set_scrollable(screen, false);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(screen, col(color::Bg), 0);

    // --- Status bar -------------------------------------------------------
    const int bar_height = dp(46);
    const int dots_height = dp(22);
    const int margin = dp(22);

    u.title = text(screen, "", 20, color::Text);
    lv_obj_set_style_text_letter_space(u.title, dp(1), 0);
    lv_obj_align(u.title, LV_ALIGN_TOP_LEFT, margin, (bar_height - dp(22)) / 2 + dp(2));

    u.clock = text(screen, "--:--", 20, color::Text);
    lv_obj_align(u.clock, LV_ALIGN_TOP_RIGHT, -margin, (bar_height - dp(22)) / 2 + dp(2));

    u.outdoor = text(screen, "", 16, color::TextDim);
    lv_obj_align(u.outdoor, LV_ALIGN_TOP_RIGHT, -margin - dp(78), (bar_height - dp(18)) / 2 + dp(2));

    u.link = text(screen, "", 14, color::TextDim);
    lv_obj_set_style_text_letter_space(u.link, dp(1), 0);
    lv_obj_align(u.link, LV_ALIGN_TOP_RIGHT, -margin - dp(170), (bar_height - dp(16)) / 2 + dp(2));

    // --- Swipeable pages --------------------------------------------------
    const int page_height = height - bar_height - dots_height;
    u.tileview = lv_tileview_create(screen);
    lv_obj_remove_style_all(u.tileview);
    lv_obj_set_pos(u.tileview, 0, bar_height);
    lv_obj_set_size(u.tileview, width, page_height);
    lv_obj_set_scrollbar_mode(u.tileview, LV_SCROLLBAR_MODE_OFF);
    lv_obj_add_event_cb(u.tileview, on_tile_changed, LV_EVENT_VALUE_CHANGED, nullptr);

    using Factory = Page (*)(const PageContext&);
    const Factory factories[] = {page_flow_create, page_energy_create, page_heatpump_create};
    uint8_t column = 0;
    for (Factory factory : factories) {
        lv_obj_t* tile = lv_tileview_add_tile(u.tileview, column++, 0, LV_DIR_HOR);
        // Keep the tile's own size and position styles; only strip the theme look.
        lv_obj_set_style_bg_opa(tile, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(tile, 0, 0);
        lv_obj_set_style_pad_all(tile, 0, 0);
        lv_obj_set_style_radius(tile, 0, 0);
        lv_obj_set_scrollable(tile, false);
        u.tiles.push_back(tile);
        u.pages.push_back(factory(PageContext{tile, width, page_height, u.config}));
    }

    // --- Page indicator ---------------------------------------------------
    lv_obj_t* dots = plain(screen);
    lv_obj_set_size(dots, LV_SIZE_CONTENT, dp(8));
    lv_obj_set_flex_flow(dots, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(dots, dp(8), 0);
    lv_obj_align(dots, LV_ALIGN_BOTTOM_MID, 0, -(dots_height - dp(8)) / 2 - dp(2));
    for (size_t i = 0; i < u.pages.size(); ++i) {
        lv_obj_t* dot = plain(dots);
        lv_obj_set_size(dot, dp(8), dp(8));
        lv_obj_set_style_radius(dot, dp(4), 0);
        lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
        u.dots.push_back(dot);
    }

    u.on_page_changed = std::move(on_page_changed);
    int start = config.start_page - 1;
    if (start < 0 || start >= static_cast<int>(u.pages.size())) start = 0;
    lv_tileview_set_tile_by_index(u.tileview, static_cast<uint32_t>(start), 0, LV_ANIM_OFF);
    show_page_state(start);

    // --- Timers -----------------------------------------------------------
    u.last_animate_ms = lv_tick_get();
    u.demo_start_ms = lv_tick_get();
    if (config.demo) {
        demo::fill(store, 0);
        lv_timer_create(demo_timer, 1000, nullptr);
    }
    lv_timer_create(data_timer, 200, nullptr);
    lv_timer_create(clock_timer, 1000, nullptr);
    lv_timer_create(animate_timer, 33, nullptr);
    clock_timer(nullptr);
    data_timer(nullptr);
}

int page_count() { return g_ui ? static_cast<int>(g_ui->pages.size()) : 0; }

int page() { return g_ui ? g_ui->current + 1 : 0; }

void set_page(int number, bool animate) {
    if (!g_ui) return;
    Ui& u = *g_ui;
    const int count = static_cast<int>(u.pages.size());
    if (number < 1) number = 1;
    if (number > count) number = count;
    lv_tileview_set_tile_by_index(u.tileview, static_cast<uint32_t>(number - 1), 0, animate ? LV_ANIM_ON : LV_ANIM_OFF);
    if (number - 1 != u.current) show_page_state(number - 1);
}

}  // namespace ui
