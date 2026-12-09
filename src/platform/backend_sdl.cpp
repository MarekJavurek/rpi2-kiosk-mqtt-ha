// Desktop simulator: an SDL2 window with the mouse acting as the touchscreen.

#include <cstdlib>

#include "config.h"
#include "platform.h"

namespace platform {

const char* name() { return "sdl"; }

lv_display_t* init(const Config&, const volatile std::sig_atomic_t*) {
    // KIOSK_SIM_WIDTH / KIOSK_SIM_HEIGHT pick the simulated panel size.
    const char* w = std::getenv("KIOSK_SIM_WIDTH");
    const char* h = std::getenv("KIOSK_SIM_HEIGHT");
    int32_t width = w ? std::atoi(w) : 1024;
    int32_t height = h ? std::atoi(h) : 600;
    if (width < 320) width = 1024;
    if (height < 240) height = 600;

    lv_display_t* display = lv_sdl_window_create(width, height);
    if (!display) return nullptr;
    if (lv_indev_t* mouse = lv_sdl_mouse_create()) lv_indev_set_display(mouse, display);
    return display;
}

}  // namespace platform
