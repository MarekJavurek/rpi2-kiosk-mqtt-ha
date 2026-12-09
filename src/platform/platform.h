#pragma once

#include <lvgl/lvgl.h>

#include <csignal>
#include <cstdint>
#include <string>

struct Config;

/// On-screen backend selected at build time (KIOSK_BACKEND).
namespace platform {

/// "drm", "sdl" or "none".
const char* name();

/// Install a monotonic millisecond clock as LVGL's tick source.
void use_system_tick();

/// Create the display and its input devices.
/// The DRM backend waits here until a display is connected; `running` lets a
/// signal handler abort that wait. Returns nullptr when no display is available.
lv_display_t* init(const Config& config, const volatile std::sig_atomic_t* running);

}  // namespace platform

/// Off-screen display that renders into memory. Always compiled in; used for
/// documentation screenshots (--snapshot) and render timing (--benchmark).
namespace headless {

lv_display_t* create(int32_t width, int32_t height);

/// Advance the fake clock and run LVGL, in 16 ms steps.
void advance(uint32_t milliseconds);

/// Number of frames rendered so far.
uint32_t frames();

/// Write the current frame as a 24-bit BMP.
bool save_bmp(const std::string& path);

}  // namespace headless
