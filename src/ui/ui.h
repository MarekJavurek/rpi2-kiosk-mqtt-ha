#pragma once

#include <lvgl/lvgl.h>

#include <functional>

#include "config.h"
#include "data_store.h"

namespace ui {

/// One swipeable page. Pages only know how to draw `Data`; they never talk to
/// MQTT, so adding a page means writing one file and listing it in ui.cpp.
struct Page {
    const char* title = "";
    std::function<void(const Data&)> update;           // new values arrived
    std::function<void(uint32_t elapsed_ms)> animate;  // called ~30x per second while visible
};

struct PageContext {
    lv_obj_t* tile;  // parent for the page's widgets
    int width;
    int height;
    const Config& config;
};

Page page_flow_create(const PageContext& context);
Page page_energy_create(const PageContext& context);
Page page_heatpump_create(const PageContext& context);

/// Build the whole UI on the default display.
/// `on_page_changed` receives the 1-based page number.
void create(DataStore& store, const Config& config, std::function<void(int)> on_page_changed);

int page_count();
int page();
/// Show page `number` (1 = first).
void set_page(int number, bool animate);

}  // namespace ui
