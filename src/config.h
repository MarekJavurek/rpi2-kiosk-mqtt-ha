#pragma once

#include <string>

/// Runtime configuration. Everything comes from environment variables so that
/// no host names, addresses or credentials ever live in the repository.
/// See config/kiosk.example.env for the full list.
struct Config {
    // MQTT
    std::string mqtt_host;            // KIOSK_MQTT_HOST (empty = MQTT disabled)
    int mqtt_port = 1883;             // KIOSK_MQTT_PORT
    std::string mqtt_user;            // KIOSK_MQTT_USER
    std::string mqtt_password;        // KIOSK_MQTT_PASSWORD
    std::string mqtt_prefix = "kiosk";          // KIOSK_MQTT_PREFIX
    std::string mqtt_client_id = "rpi2-kiosk";  // KIOSK_MQTT_CLIENT_ID
    bool mqtt_observer = false;       // KIOSK_MQTT_OBSERVER: read values only, publish nothing

    // Home Assistant MQTT discovery
    bool ha_discovery = true;                        // KIOSK_HA_DISCOVERY
    std::string ha_discovery_prefix = "homeassistant";  // KIOSK_HA_DISCOVERY_PREFIX
    std::string device_name = "Kiosk";               // KIOSK_DEVICE_NAME

    // Display and input
    std::string drm_device = "auto";    // KIOSK_DRM_DEVICE (e.g. /dev/dri/card0)
    std::string touch_device = "auto";  // KIOSK_TOUCH_DEVICE (e.g. /dev/input/event0)

    // Behaviour
    bool demo = false;    // KIOSK_DEMO: animate built-in sample data, no MQTT
    int start_page = 1;   // KIOSK_START_PAGE (1 = first page)

    // Gauge scaling
    double pv_peak_w = 10000;      // KIOSK_PV_PEAK_W
    double hp_max_heat_w = 12000;  // KIOSK_HP_MAX_HEAT_W
    double cop_max = 6;            // KIOSK_COP_MAX
    int chart_minutes = 60;        // KIOSK_CHART_MINUTES

    static Config from_env();

    /// Read KEY=value lines from a file into the environment (same format as
    /// the systemd EnvironmentFile). For running outside systemd, e.g. the
    /// desktop simulator. Returns false and sets `error` if it cannot be read.
    static bool load_env_file(const std::string& path, std::string& error);
};
