// rpi2-kiosk-mqtt-ha: a native LVGL touch dashboard fed over MQTT.

#include <lvgl/lvgl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "config.h"
#include "data_store.h"
#include "platform/platform.h"
#include "ui/ui.h"

#ifdef KIOSK_WITH_MQTT
#include "mqtt_client.h"
#endif

namespace {

volatile std::sig_atomic_t g_running = 1;

void on_signal(int) { g_running = 0; }

void usage() {
    std::printf(
        "kiosk " KIOSK_VERSION " - LVGL touch dashboard fed over MQTT\n\n"
        "Usage: kiosk [options]\n"
        "  --env-file FILE      read KIOSK_* settings from FILE (KEY=value lines) first\n"
        "  --demo               show built-in sample data instead of MQTT (same as KIOSK_DEMO=1)\n"
        "  --snapshot DIR       render every page to DIR/page-N.bmp with sample data and exit\n"
        "  --benchmark          time software rendering of every page and exit\n"
        "  --check-mqtt         connect to the broker, list the values received and exit\n"
        "  --size WIDTHxHEIGHT  panel size for --snapshot / --benchmark (default 1024x600)\n"
        "  --version            print the version\n"
        "  --help               this text\n\n"
        "Configuration comes from KIOSK_* environment variables, see config/kiosk.example.env.\n");
}

double now_ms() {
    using namespace std::chrono;
    return duration<double, std::milli>(steady_clock::now().time_since_epoch()).count();
}

#ifdef KIOSK_WITH_MQTT
/// Diagnostic for a kiosk without a screen attached: does the login work and
/// is anything being published for us? Connects as a silent observer.
int run_mqtt_check(const Config& config) {
    if (config.mqtt_host.empty()) {
        std::fprintf(stderr, "KIOSK_MQTT_HOST is not set.\n");
        return 2;
    }
    std::printf("broker %s:%d, user '%s', topics %s/state/#\n", config.mqtt_host.c_str(), config.mqtt_port,
                config.mqtt_user.c_str(), config.mqtt_prefix.c_str());
    // Its own client id, so the check never takes over a running kiosk's session.
    Config probe = config;
    probe.mqtt_client_id += "-check";
    DataStore store;
    MqttClient mqtt(probe, store, 0, true);
    if (!mqtt.start()) return 1;

    // Wait for the connection, then a little longer for retained values.
    LinkState link = LinkState::Connecting;
    for (int i = 0; i < 80 && link != LinkState::Online; ++i) {
        usleep(100 * 1000);
        link = store.link();
        if (link == LinkState::Offline && !mqtt.last_error().empty()) break;
    }
    if (link != LinkState::Online) {
        const std::string reason = mqtt.last_error();
        std::printf("NOT CONNECTED: %s\n", reason.empty() ? "no answer from the broker" : reason.c_str());
        mqtt.stop();
        return 1;
    }
    usleep(1500 * 1000);
    const Data data = store.snapshot();
    std::printf("CONNECTED, %zu value(s) received\n", data.values.size());
    std::vector<std::string> keys;
    for (const auto& entry : data.values) keys.push_back(entry.first);
    std::sort(keys.begin(), keys.end());
    for (const std::string& key : keys) std::printf("  %-22s %g\n", key.c_str(), data.get(key));
    if (keys.empty())
        std::printf("Nothing is published (retained) under %s/state/ yet.\n", config.mqtt_prefix.c_str());
    mqtt.stop();
    return 0;
}
#endif

int run_offscreen(Config config, const std::string& snapshot_dir, bool benchmark, int width, int height) {
    lv_init();
    lv_display_t* display = headless::create(width, height);
    DataStore store;
    config.demo = true;
    ui::create(store, config, nullptr);

    if (!snapshot_dir.empty()) {
        mkdir(snapshot_dir.c_str(), 0755);
        for (int page = 1; page <= ui::page_count(); ++page) {
            ui::set_page(page, false);
            headless::advance(1500);
            const std::string path = snapshot_dir + "/page-" + std::to_string(page) + ".bmp";
            if (!headless::save_bmp(path)) {
                std::fprintf(stderr, "cannot write %s\n", path.c_str());
                return 1;
            }
            std::printf("wrote %s\n", path.c_str());
        }
    }

    if (benchmark) {
        std::printf("software rendering at %dx%d, %d-bit colour\n", width, height, LV_COLOR_DEPTH);
        for (int page = 1; page <= ui::page_count(); ++page) {
            ui::set_page(page, false);
            headless::advance(500);
            const int rounds = 20;
            const double start = now_ms();
            for (int i = 0; i < rounds; ++i) {
                lv_obj_invalidate(lv_screen_active());
                lv_refr_now(display);
            }
            const double per_frame = (now_ms() - start) / rounds;
            std::printf("  page %d full redraw: %6.1f ms  (%.0f fps)\n", page, per_frame, 1000.0 / per_frame);
        }

        // Live updates only repaint what changed (moving dots, new values).
        ui::set_page(1, false);
        headless::advance(500);
        uint32_t frames = headless::frames();
        double start = now_ms();
        headless::advance(3000);
        frames = headless::frames() - frames;
        if (frames) std::printf("  page 1 animation:   %6.1f ms per frame\n", (now_ms() - start) / frames);

        // A swipe redraws both pages every frame.
        frames = headless::frames();
        start = now_ms();
        ui::set_page(2, true);
        headless::advance(600);
        frames = headless::frames() - frames;
        if (frames) std::printf("  swipe 1 -> 2:       %6.1f ms per frame\n", (now_ms() - start) / frames);
    }
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    // Settings from a file must be in the environment before they are read.
    for (int i = 1; i + 1 < argc; ++i) {
        if (std::string(argv[i]) == "--env-file") {
            std::string error;
            if (!Config::load_env_file(argv[i + 1], error)) {
                std::fprintf(stderr, "cannot read %s\n", error.c_str());
                return 2;
            }
        }
    }
    Config config = Config::from_env();
    std::string snapshot_dir;
    bool benchmark = false;
    bool check_mqtt = false;
    int width = 1024;
    int height = 600;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            usage();
            return 0;
        } else if (arg == "--version") {
            std::printf("kiosk " KIOSK_VERSION " (backend: %s)\n", platform::name());
            return 0;
        } else if (arg == "--env-file" && i + 1 < argc) {
            ++i;  // already loaded above
        } else if (arg == "--demo") {
            config.demo = true;
        } else if (arg == "--benchmark") {
            benchmark = true;
        } else if (arg == "--check-mqtt") {
            check_mqtt = true;
        } else if (arg == "--snapshot" && i + 1 < argc) {
            snapshot_dir = argv[++i];
        } else if (arg == "--size" && i + 1 < argc) {
            if (std::sscanf(argv[++i], "%dx%d", &width, &height) != 2 || width < 320 || height < 240) {
                std::fprintf(stderr, "--size expects WIDTHxHEIGHT, e.g. 800x480\n");
                return 2;
            }
        } else {
            std::fprintf(stderr, "unknown option: %s\n\n", arg.c_str());
            usage();
            return 2;
        }
    }

    if (check_mqtt) {
#ifdef KIOSK_WITH_MQTT
        return run_mqtt_check(config);
#else
        std::fprintf(stderr, "This build has no MQTT support (KIOSK_WITH_MQTT=OFF).\n");
        return 2;
#endif
    }
    if (benchmark || !snapshot_dir.empty()) return run_offscreen(config, snapshot_dir, benchmark, width, height);

    std::signal(SIGINT, on_signal);
    std::signal(SIGTERM, on_signal);

    lv_init();
    platform::use_system_tick();
    if (!platform::init(config, &g_running)) return g_running ? 1 : 0;

    DataStore store;
    if (!config.demo && config.mqtt_host.empty())
        std::fprintf(stderr, "KIOSK_MQTT_HOST is not set: nothing to show. Set it, or use KIOSK_DEMO=1.\n");

#ifdef KIOSK_WITH_MQTT
    std::unique_ptr<MqttClient> mqtt;
    ui::create(store, config, [&mqtt](int page) {
        if (mqtt) mqtt->publish_page(page);
    });
    if (!config.demo && !config.mqtt_host.empty()) {
        mqtt = std::make_unique<MqttClient>(config, store, ui::page_count(), config.mqtt_observer);
        mqtt->publish_page(ui::page());  // remembered and sent once connected
        mqtt->start();
    }
#else
    ui::create(store, config, nullptr);
#endif

    while (g_running) {
        uint32_t idle = lv_timer_handler();
        if (idle > 30) idle = 30;
        if (idle < 1) idle = 1;
        usleep(idle * 1000);
    }

#ifdef KIOSK_WITH_MQTT
    if (mqtt) mqtt->stop();
#endif
    return 0;
}
