// Linux KMS/DRM display with evdev touch input. No X11 or Wayland needed.

#include <fcntl.h>
#include <unistd.h>
#include <xf86drm.h>
#include <xf86drmMode.h>

#include <cstdio>
#include <string>

#include "config.h"
#include "platform.h"

namespace {

/// True if the DRM device has a connector with a display attached.
bool has_connected_display(const std::string& path) {
    int fd = open(path.c_str(), O_RDWR | O_CLOEXEC);
    if (fd < 0) return false;

    bool connected = false;
    if (drmModeRes* resources = drmModeGetResources(fd)) {
        for (int i = 0; i < resources->count_connectors && !connected; ++i) {
            if (drmModeConnector* connector = drmModeGetConnector(fd, resources->connectors[i])) {
                connected = connector->connection == DRM_MODE_CONNECTED && connector->count_modes > 0;
                drmModeFreeConnector(connector);
            }
        }
        drmModeFreeResources(resources);
    }
    close(fd);
    return connected;
}

std::string find_display(const Config& config) {
    if (config.drm_device != "auto") return has_connected_display(config.drm_device) ? config.drm_device : "";
    for (int i = 0; i < 8; ++i) {
        std::string path = "/dev/dri/card" + std::to_string(i);
        if (has_connected_display(path)) return path;
    }
    return "";
}

void on_input_found(lv_indev_t* indev, lv_evdev_type_t, void* display) {
    lv_indev_set_display(indev, static_cast<lv_display_t*>(display));
}

}  // namespace

namespace platform {

const char* name() { return "drm"; }

lv_display_t* init(const Config& config, const volatile std::sig_atomic_t* running) {
    // A kiosk is often powered up before its screen, so wait instead of failing.
    std::string device = find_display(config);
    if (device.empty()) std::fprintf(stderr, "display: none connected yet, waiting...\n");
    while (device.empty()) {
        if (running && !*running) return nullptr;
        sleep(2);
        device = find_display(config);
    }

    lv_display_t* display = lv_linux_drm_create();
    if (!display || lv_linux_drm_set_file(display, device.c_str(), -1) != LV_RESULT_OK) {
        std::fprintf(stderr, "display: cannot set up %s (is another program using the screen?)\n", device.c_str());
        return nullptr;
    }
    std::fprintf(stderr, "display: %s %dx%d\n", device.c_str(), static_cast<int>(lv_display_get_horizontal_resolution(display)),
                 static_cast<int>(lv_display_get_vertical_resolution(display)));

    if (config.touch_device == "auto") {
        // Picks up touchscreens already present and ones plugged in later.
        if (lv_evdev_discovery_start(on_input_found, display) != LV_RESULT_OK)
            std::fprintf(stderr, "touch: input discovery failed, set KIOSK_TOUCH_DEVICE\n");
    } else if (lv_indev_t* touch = lv_evdev_create(LV_INDEV_TYPE_POINTER, config.touch_device.c_str())) {
        lv_indev_set_display(touch, display);
    } else {
        std::fprintf(stderr, "touch: cannot open %s\n", config.touch_device.c_str());
    }
    return display;
}

}  // namespace platform
