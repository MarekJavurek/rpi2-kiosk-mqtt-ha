#pragma once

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
    MqttClient(const Config& config, DataStore& store, int page_count);
    ~MqttClient();

    MqttClient(const MqttClient&) = delete;
    MqttClient& operator=(const MqttClient&) = delete;

    /// Start connecting in the background. Reconnects on its own.
    bool start();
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
    mosquitto* mosq_ = nullptr;
    bool started_ = false;
    int last_page_ = 0;

    std::string state_prefix_;
    std::string status_topic_;
    std::string page_topic_;
    std::string cmd_page_topic_;
};
