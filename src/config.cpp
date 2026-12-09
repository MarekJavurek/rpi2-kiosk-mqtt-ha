#include "config.h"

#include <strings.h>

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <fstream>

namespace {

std::string env_str(const char* name, const std::string& fallback) {
    const char* v = std::getenv(name);
    return (v && *v) ? std::string(v) : fallback;
}

int env_int(const char* name, int fallback) {
    const char* v = std::getenv(name);
    if (!v || !*v) return fallback;
    char* end = nullptr;
    long n = std::strtol(v, &end, 10);
    return (end && *end == '\0') ? static_cast<int>(n) : fallback;
}

double env_double(const char* name, double fallback) {
    const char* v = std::getenv(name);
    if (!v || !*v) return fallback;
    char* end = nullptr;
    double n = std::strtod(v, &end);
    return (end && *end == '\0') ? n : fallback;
}

bool env_bool(const char* name, bool fallback) {
    const char* v = std::getenv(name);
    if (!v || !*v) return fallback;
    return !std::strcmp(v, "1") || !strcasecmp(v, "true") || !strcasecmp(v, "yes") || !strcasecmp(v, "on");
}

}  // namespace

bool Config::load_env_file(const std::string& path, std::string& error) {
    std::ifstream file(path);
    if (!file) {
        error = path + ": " + std::strerror(errno);
        return false;
    }
    std::string line;
    while (std::getline(file, line)) {
        // Strip the line ending and surrounding blanks; skip comments.
        const size_t begin = line.find_first_not_of(" \t");
        if (begin == std::string::npos || line[begin] == '#') continue;
        const size_t end = line.find_last_not_of(" \t\r\n");
        line = line.substr(begin, end - begin + 1);

        const size_t equals = line.find('=');
        if (equals == std::string::npos || equals == 0) continue;
        const std::string key = line.substr(0, equals);
        std::string value = line.substr(equals + 1);
        if (value.size() >= 2 && (value.front() == '"' || value.front() == '\'') && value.back() == value.front())
            value = value.substr(1, value.size() - 2);
        setenv(key.c_str(), value.c_str(), 1);
    }
    return true;
}

Config Config::from_env() {
    Config c;
    c.mqtt_host = env_str("KIOSK_MQTT_HOST", c.mqtt_host);
    c.mqtt_port = env_int("KIOSK_MQTT_PORT", c.mqtt_port);
    c.mqtt_user = env_str("KIOSK_MQTT_USER", c.mqtt_user);
    c.mqtt_password = env_str("KIOSK_MQTT_PASSWORD", c.mqtt_password);
    c.mqtt_prefix = env_str("KIOSK_MQTT_PREFIX", c.mqtt_prefix);
    c.mqtt_client_id = env_str("KIOSK_MQTT_CLIENT_ID", c.mqtt_client_id);
    c.mqtt_observer = env_bool("KIOSK_MQTT_OBSERVER", c.mqtt_observer);

    c.ha_discovery = env_bool("KIOSK_HA_DISCOVERY", c.ha_discovery);
    c.ha_discovery_prefix = env_str("KIOSK_HA_DISCOVERY_PREFIX", c.ha_discovery_prefix);
    c.device_name = env_str("KIOSK_DEVICE_NAME", c.device_name);

    c.drm_device = env_str("KIOSK_DRM_DEVICE", c.drm_device);
    c.touch_device = env_str("KIOSK_TOUCH_DEVICE", c.touch_device);

    c.demo = env_bool("KIOSK_DEMO", c.demo);
    c.start_page = env_int("KIOSK_START_PAGE", c.start_page);

    c.pv_peak_w = env_double("KIOSK_PV_PEAK_W", c.pv_peak_w);
    c.hp_max_heat_w = env_double("KIOSK_HP_MAX_HEAT_W", c.hp_max_heat_w);
    c.cop_max = env_double("KIOSK_COP_MAX", c.cop_max);
    c.chart_minutes = env_int("KIOSK_CHART_MINUTES", c.chart_minutes);

    // Trailing slashes in the prefix would produce "kiosk//state/...".
    while (!c.mqtt_prefix.empty() && c.mqtt_prefix.back() == '/') c.mqtt_prefix.pop_back();
    if (c.mqtt_prefix.empty()) c.mqtt_prefix = "kiosk";
    if (c.pv_peak_w <= 0) c.pv_peak_w = 10000;
    if (c.hp_max_heat_w <= 0) c.hp_max_heat_w = 12000;
    if (c.cop_max <= 0) c.cop_max = 6;
    if (c.chart_minutes < 5) c.chart_minutes = 5;
    return c;
}
