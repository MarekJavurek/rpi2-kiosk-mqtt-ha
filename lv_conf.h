/**
 * LVGL configuration for the kiosk.
 *
 * Only options that differ from LVGL's defaults are listed. The KIOSK_* macros
 * come from CMake (see CMakeLists.txt), so one file serves every backend.
 */
#ifndef LV_CONF_H
#define LV_CONF_H

/* 32-bit XRGB8888: what the Linux DRM dumb-buffer backend scans out. */
#define LV_COLOR_FORMAT_DEFAULT LV_COLOR_FORMAT_XRGB8888

/* Use the C library instead of LVGL's built-in allocator and helpers. */
#define LV_USE_STDLIB_MALLOC  LV_STDLIB_CLIB
#define LV_USE_STDLIB_STRING  LV_STDLIB_CLIB
#define LV_USE_STDLIB_SPRINTF LV_STDLIB_CLIB

/* Refresh and input period in milliseconds (33 ms = 30 fps). */
#define LV_DEF_REFR_PERIOD 33

/* Optional parallel software rendering. */
#ifndef KIOSK_DRAW_UNITS
#define KIOSK_DRAW_UNITS 1
#endif
#if KIOSK_DRAW_UNITS > 1
#define LV_USE_OS LV_OS_PTHREAD
#define LV_DRAW_SW_DRAW_UNIT_CNT KIOSK_DRAW_UNITS
#else
#define LV_USE_OS LV_OS_NONE
#endif

/* NEON blending on ARMv7 (Raspberry Pi 2). */
#ifdef KIOSK_NEON
#define LV_USE_DRAW_SW_ASM LV_DRAW_SW_ASM_NEON
#endif

/* Logging goes to stderr, which systemd forwards to the journal. */
#define LV_USE_LOG 1
#define LV_LOG_LEVEL LV_LOG_LEVEL_WARN
#define LV_LOG_PRINTF 1

/* Fonts used by the UI; the theme picks the closest size for the display. */
#define LV_FONT_MONTSERRAT_10 1
#define LV_FONT_MONTSERRAT_12 1
#define LV_FONT_MONTSERRAT_14 1
#define LV_FONT_MONTSERRAT_16 1
#define LV_FONT_MONTSERRAT_18 1
#define LV_FONT_MONTSERRAT_20 1
#define LV_FONT_MONTSERRAT_22 1
#define LV_FONT_MONTSERRAT_24 1
#define LV_FONT_MONTSERRAT_28 1
#define LV_FONT_MONTSERRAT_32 1
#define LV_FONT_MONTSERRAT_36 1
#define LV_FONT_MONTSERRAT_40 1
#define LV_FONT_MONTSERRAT_48 1
#define LV_FONT_DEFAULT &lv_font_montserrat_16

/* Display and input drivers. */
#ifdef KIOSK_BACKEND_DRM
#define LV_USE_LINUX_DRM 1
#define LV_USE_EVDEV 1
#endif
#ifdef KIOSK_BACKEND_SDL
#define LV_USE_SDL 1
#endif

/* Optional FPS / CPU overlay for tuning. */
#ifdef KIOSK_PERF_MONITOR
#define LV_USE_SYSMON 1
#define LV_USE_PERF_MONITOR 1
#endif

#define LV_BUILD_EXAMPLES 0
#define LV_BUILD_DEMOS 0

#endif /* LV_CONF_H */
