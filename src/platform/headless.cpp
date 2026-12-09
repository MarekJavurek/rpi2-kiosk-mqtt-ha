#include "platform.h"

#include <time.h>

#include <cstdio>
#include <vector>

namespace {

uint32_t g_fake_ms = 0;
uint32_t g_frames = 0;
int32_t g_width = 0;
int32_t g_height = 0;
std::vector<uint8_t> g_buffer;  // XRGB8888, one full frame

uint32_t fake_tick() { return g_fake_ms; }

void flush_cb(lv_display_t* display, const lv_area_t*, uint8_t*) {
    if (lv_display_flush_is_last(display)) ++g_frames;
    lv_display_flush_ready(display);
}

uint32_t system_tick() {
    timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<uint32_t>(ts.tv_sec * 1000ull + ts.tv_nsec / 1000000ull);
}

}  // namespace

namespace platform {

void use_system_tick() { lv_tick_set_cb(system_tick); }

}  // namespace platform

namespace headless {

lv_display_t* create(int32_t width, int32_t height) {
    g_width = width;
    g_height = height;
    g_buffer.assign(static_cast<size_t>(width) * height * 4, 0);
    lv_tick_set_cb(fake_tick);

    lv_display_t* display = lv_display_create(width, height);
    lv_display_set_flush_cb(display, flush_cb);
    lv_display_set_buffers(display, g_buffer.data(), nullptr, static_cast<uint32_t>(g_buffer.size()),
                           LV_DISPLAY_RENDER_MODE_DIRECT);
    return display;
}

void advance(uint32_t milliseconds) {
    for (uint32_t elapsed = 0; elapsed < milliseconds; elapsed += 16) {
        g_fake_ms += 16;
        lv_timer_handler();
    }
}

uint32_t frames() { return g_frames; }

bool save_bmp(const std::string& path) {
    if (g_buffer.empty()) return false;
    FILE* file = std::fopen(path.c_str(), "wb");
    if (!file) return false;

    const uint32_t row = (static_cast<uint32_t>(g_width) * 3 + 3) & ~3u;
    const uint32_t image_size = row * static_cast<uint32_t>(g_height);
    const uint32_t file_size = 54 + image_size;

    uint8_t header[54] = {'B', 'M'};
    auto put32 = [&](int offset, uint32_t value) {
        header[offset] = value & 0xFF;
        header[offset + 1] = (value >> 8) & 0xFF;
        header[offset + 2] = (value >> 16) & 0xFF;
        header[offset + 3] = (value >> 24) & 0xFF;
    };
    put32(2, file_size);
    put32(10, 54);
    put32(14, 40);
    put32(18, static_cast<uint32_t>(g_width));
    put32(22, static_cast<uint32_t>(g_height));
    header[26] = 1;   // planes
    header[28] = 24;  // bits per pixel
    put32(34, image_size);
    std::fwrite(header, 1, sizeof(header), file);

    std::vector<uint8_t> line(row, 0);
    for (int32_t y = g_height - 1; y >= 0; --y) {  // BMP rows are bottom-up
        const uint8_t* src = &g_buffer[static_cast<size_t>(y) * g_width * 4];
        for (int32_t x = 0; x < g_width; ++x) {
            line[x * 3 + 0] = src[x * 4 + 0];  // B
            line[x * 3 + 1] = src[x * 4 + 1];  // G
            line[x * 3 + 2] = src[x * 4 + 2];  // R
        }
        std::fwrite(line.data(), 1, row, file);
    }
    std::fclose(file);
    return true;
}

}  // namespace headless
