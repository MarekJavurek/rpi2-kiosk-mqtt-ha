cmake_minimum_required(VERSION 3.16)
project(rpi2-kiosk-mqtt-ha VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# ---------------------------------------------------------------------------
# Options
# ---------------------------------------------------------------------------
set(KIOSK_BACKEND "drm" CACHE STRING
    "On-screen backend: drm (Linux KMS + evdev touch), sdl (desktop simulator) or none (snapshots only)")
set_property(CACHE KIOSK_BACKEND PROPERTY STRINGS drm sdl none)

option(KIOSK_WITH_MQTT "Build the MQTT client (needs libmosquitto)" ON)
option(KIOSK_PERF_MONITOR "Show LVGL's FPS / CPU overlay" OFF)
set(KIOSK_DRAW_UNITS "1" CACHE STRING "Parallel software render threads (1 = single threaded)")
set(KIOSK_LVGL_TAG "v9.6.0" CACHE STRING "LVGL release fetched when KIOSK_LVGL_DIR is not set")
set(KIOSK_LVGL_DIR "" CACHE PATH "Use an existing LVGL checkout instead of fetching one")

# The Raspberry Pi 2 is an ARMv7 Cortex-A7 with NEON, but 32-bit Raspberry Pi OS
# compiles for ARMv6 by default. Target the real CPU unless told otherwise.
if(CMAKE_SYSTEM_PROCESSOR MATCHES "^armv7")
  set(_kiosk_default_cpu_flags "-march=armv7-a;-mfpu=neon-vfpv4;-mtune=cortex-a7")
  set(_kiosk_default_neon ON)
else()
  set(_kiosk_default_cpu_flags "")
  set(_kiosk_default_neon OFF)
endif()
set(KIOSK_CPU_FLAGS "${_kiosk_default_cpu_flags}" CACHE STRING "Extra CPU tuning flags (semicolon separated)")
option(KIOSK_NEON "Use LVGL's NEON blending routines" ${_kiosk_default_neon})

if(KIOSK_CPU_FLAGS)
  add_compile_options(${KIOSK_CPU_FLAGS})
endif()

# ---------------------------------------------------------------------------
# LVGL
# ---------------------------------------------------------------------------
set(LV_BUILD_CONF_PATH "${CMAKE_CURRENT_SOURCE_DIR}/lv_conf.h" CACHE PATH "" FORCE)
set(CONFIG_LV_BUILD_DEMOS OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_USE_THORVG OFF CACHE BOOL "" FORCE)
set(LV_BUILD_INSTALL OFF CACHE BOOL "" FORCE)

if(KIOSK_BACKEND STREQUAL "drm")
  set(CONFIG_LV_USE_LINUX_DRM ON CACHE BOOL "" FORCE)
elseif(KIOSK_BACKEND STREQUAL "sdl")
  set(CONFIG_LV_USE_SDL ON CACHE BOOL "" FORCE)
elseif(NOT KIOSK_BACKEND STREQUAL "none")
  message(FATAL_ERROR "KIOSK_BACKEND must be drm, sdl or none (got '${KIOSK_BACKEND}')")
endif()

if(KIOSK_LVGL_DIR)
  add_subdirectory("${KIOSK_LVGL_DIR}" lvgl EXCLUDE_FROM_ALL)
else()
  include(FetchContent)
  FetchContent_Declare(lvgl
    GIT_REPOSITORY https://github.com/lvgl/lvgl.git
    GIT_TAG ${KIOSK_LVGL_TAG}
    GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(lvgl)
endif()

# lv_conf.h reads these, so both LVGL and the app must see them.
if(KIOSK_BACKEND STREQUAL "drm")
  target_compile_definitions(lvgl PUBLIC KIOSK_BACKEND_DRM=1)
elseif(KIOSK_BACKEND STREQUAL "sdl")
  target_compile_definitions(lvgl PUBLIC KIOSK_BACKEND_SDL=1)
endif()
target_compile_definitions(lvgl PUBLIC KIOSK_DRAW_UNITS=${KIOSK_DRAW_UNITS})
if(KIOSK_NEON)
  target_compile_definitions(lvgl PUBLIC KIOSK_NEON=1)
endif()
if(KIOSK_PERF_MONITOR)
  target_compile_definitions(lvgl PUBLIC KIOSK_PERF_MONITOR=1)
endif()

# ---------------------------------------------------------------------------
# Application
# ---------------------------------------------------------------------------
add_executable(kiosk
  src/main.cpp
  src/config.cpp
  src/data_store.cpp
  src/demo_source.cpp
  src/platform/headless.cpp
  src/ui/common.cpp
  src/ui/ui.cpp
  src/ui/page_flow.cpp
  src/ui/page_energy.cpp
  src/ui/page_heatpump.cpp)

target_include_directories(kiosk PRIVATE src)
target_compile_options(kiosk PRIVATE -Wall -Wextra)
target_compile_definitions(kiosk PRIVATE KIOSK_VERSION="${PROJECT_VERSION}")

find_package(Threads REQUIRED)
target_link_libraries(kiosk PRIVATE lvgl Threads::Threads)

if(KIOSK_BACKEND STREQUAL "drm")
  find_package(PkgConfig REQUIRED)
  pkg_check_modules(LIBDRM REQUIRED IMPORTED_TARGET libdrm)
  target_sources(kiosk PRIVATE src/platform/backend_drm.cpp)
  target_link_libraries(kiosk PRIVATE PkgConfig::LIBDRM)
elseif(KIOSK_BACKEND STREQUAL "sdl")
  target_sources(kiosk PRIVATE src/platform/backend_sdl.cpp)
else()
  target_sources(kiosk PRIVATE src/platform/backend_none.cpp)
endif()

if(KIOSK_WITH_MQTT)
  # Prefer pkg-config; fall back to a plain search so the build also works
  # where pkg-config is not installed (for example Homebrew on macOS).
  find_package(PkgConfig QUIET)
  if(PkgConfig_FOUND)
    pkg_check_modules(MOSQUITTO QUIET IMPORTED_TARGET libmosquitto)
  endif()
  if(MOSQUITTO_FOUND)
    target_link_libraries(kiosk PRIVATE PkgConfig::MOSQUITTO)
  else()
    find_path(MOSQUITTO_INCLUDE_DIR mosquitto.h)
    find_library(MOSQUITTO_LIBRARY mosquitto)
    if(NOT MOSQUITTO_INCLUDE_DIR OR NOT MOSQUITTO_LIBRARY)
      message(FATAL_ERROR
        "libmosquitto not found. Install libmosquitto-dev (Debian, Raspberry Pi OS) "
        "or mosquitto (Homebrew), or configure with -DKIOSK_WITH_MQTT=OFF.")
    endif()
    target_include_directories(kiosk PRIVATE "${MOSQUITTO_INCLUDE_DIR}")
    target_link_libraries(kiosk PRIVATE "${MOSQUITTO_LIBRARY}")
  endif()
  # libmosquitto 2.1 and newer pull <cjson/cJSON.h> into mosquitto.h, but its
  # pkg-config file does not always say where that header lives.
  find_path(CJSON_INCLUDE_DIR cjson/cJSON.h)
  if(CJSON_INCLUDE_DIR)
    target_include_directories(kiosk PRIVATE "${CJSON_INCLUDE_DIR}")
  endif()
  target_sources(kiosk PRIVATE src/mqtt_client.cpp)
  target_compile_definitions(kiosk PRIVATE KIOSK_WITH_MQTT=1)
endif()

include(GNUInstallDirs)
install(TARGETS kiosk RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
