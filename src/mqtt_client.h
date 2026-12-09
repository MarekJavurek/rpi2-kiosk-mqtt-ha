#pragma once

#include <mutex>
#include <string>

struct Config;
class DataStore;
struct mosquitto;
struct mosquitto_message;

/// MQTT link to the broker (libmosquitto, own network thread).
///
/// Topics, all under the configured prefix:
///   <prefix>/state/<key>   in   numeric values shown by the UI (retained)
///   <prefix>/cmd/page      in   switch to page N (1 = first page)
///   <prefix>/status        out  "online" / "offline" (retained, last will)
///   <prefix>/page          out  page currently shown (retained)
class MqttClient {
public:
    /// An `observer` only reads values: no last will, no status, page or discovery
    /// messages and no remote page switching. Used by `kiosk --check-mqtt` and by
    /// second instances such as the desktop simulator (KIOSK_MQTT_OBSERVER=1).
    MqttClient(const Config& config, DataStore& store, int page_count, bool observer = false);
    ~MqttClient();

    MqttClient(const MqttClient&) = delete;
    MqttClient& operator=(const MqttClient&) = delete;

    /// Start connecting in the background. Reconnects on its own.
    bool start();
    /// Why the broker refused the last connection attempt (empty if it did not).
    std::string last_error() const;
    void stop();

    /// Publish the page currently shown (1-based).
    void publish_page(int page);

private:
    static void on_connect(mosquitto* mosq, void* self, int rc);
    static void on_disconnect(mosquitto* mosq, void* self, int rc);
    static void on_message(mosquitto* mosq, void* self, const mosquitto_message* message);

    void publish(const std::string& topic, const std::string& payload, bool retain);
    void publish_discovery();

    const Config& config_;
    DataStore& store_;
    int page_count_;
    bool observer_;
    mosquitto* mosq_ = nullptr;
    bool started_ = false;
    int last_page_ = 0;

    std::string state_prefix_;
    std::string status_topic_;
    std::string page_topic_;
    std::string cmd_page_topic_;
    std::string last_error_;
    mutable std::mutex error_mutex_;
};
