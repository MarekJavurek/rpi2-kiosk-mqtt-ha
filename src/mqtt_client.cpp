#include "mqtt_client.h"

#include <mosquitto.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "config.h"
#include "data_store.h"

namespace {

std::string json_escape(const std::string& in) {
    std::string out;
    out.reserve(in.size());
    for (char c : in) {
        if (c == '"' || c == '\\') {
            out += '\\';
            out += c;
        } else if (static_cast<unsigned char>(c) >= 0x20) {
            out += c;
        }
    }
    return out;
}

}  // namespace

MqttClient::MqttClient(const Config& config, DataStore& store, int page_count, bool probe)
    : config_(config), store_(store), page_count_(page_count), probe_(probe) {
    state_prefix_ = config_.mqtt_prefix + "/state/";
    status_topic_ = config_.mqtt_prefix + "/status";
    page_topic_ = config_.mqtt_prefix + "/page";
    cmd_page_topic_ = config_.mqtt_prefix + "/cmd/page";
}

MqttClient::~MqttClient() { stop(); }

bool MqttClient::start() {
    if (started_) return true;

    mosquitto_lib_init();
    // A probe must not take over the session of a kiosk that is already running.
    const std::string client_id = probe_ ? config_.mqtt_client_id + "-check" : config_.mqtt_client_id;
    mosq_ = mosquitto_new(client_id.c_str(), true, this);
    if (!mosq_) {
        std::fprintf(stderr, "mqtt: cannot create client\n");
        return false;
    }

    if (!config_.mqtt_user.empty()) {
        mosquitto_username_pw_set(mosq_, config_.mqtt_user.c_str(),
                                  config_.mqtt_password.empty() ? nullptr : config_.mqtt_password.c_str());
    }
    if (!probe_) mosquitto_will_set(mosq_, status_topic_.c_str(), 7, "offline", 1, true);
    mosquitto_reconnect_delay_set(mosq_, 2, 30, true);
    mosquitto_connect_callback_set(mosq_, &MqttClient::on_connect);
    mosquitto_disconnect_callback_set(mosq_, &MqttClient::on_disconnect);
    mosquitto_message_callback_set(mosq_, &MqttClient::on_message);

    store_.set_link(LinkState::Connecting);
    int rc = mosquitto_connect_async(mosq_, config_.mqtt_host.c_str(), config_.mqtt_port, 30);
    if (rc != MOSQ_ERR_SUCCESS) {
        // Not fatal: the network thread keeps retrying (broker may still be booting).
        std::fprintf(stderr, "mqtt: connect to %s:%d failed (%s), retrying in background\n",
                     config_.mqtt_host.c_str(), config_.mqtt_port, mosquitto_strerror(rc));
        {
            std::lock_guard<std::mutex> lock(error_mutex_);
            last_error_ = mosquitto_strerror(rc);
        }
        store_.set_link(LinkState::Offline);
    }
    rc = mosquitto_loop_start(mosq_);
    if (rc != MOSQ_ERR_SUCCESS) {
        std::fprintf(stderr, "mqtt: cannot start network thread (%s)\n", mosquitto_strerror(rc));
        mosquitto_destroy(mosq_);
        mosq_ = nullptr;
        return false;
    }
    started_ = true;
    return true;
}

void MqttClient::stop() {
    if (!mosq_) return;
    if (started_) {
        if (!probe_) mosquitto_publish(mosq_, nullptr, status_topic_.c_str(), 7, "offline", 1, true);
        mosquitto_disconnect(mosq_);
        mosquitto_loop_stop(mosq_, false);
        started_ = false;
    }
    mosquitto_destroy(mosq_);
    mosq_ = nullptr;
    mosquitto_lib_cleanup();
}

void MqttClient::publish(const std::string& topic, const std::string& payload, bool retain) {
    if (!mosq_) return;
    mosquitto_publish(mosq_, nullptr, topic.c_str(), static_cast<int>(payload.size()), payload.data(), 1, retain);
}

std::string MqttClient::last_error() const {
    std::lock_guard<std::mutex> lock(error_mutex_);
    return last_error_;
}

void MqttClient::publish_page(int page) {
    if (probe_) return;
    last_page_ = page;
    publish(page_topic_, std::to_string(page), true);
}

void MqttClient::publish_discovery() {
    const std::string id = json_escape(config_.mqtt_client_id);
    const std::string device = "\"device\":{\"identifiers\":[\"" + id + "\"],\"name\":\"" +
                               json_escape(config_.device_name) +
                               "\",\"manufacturer\":\"rpi2-kiosk-mqtt-ha\",\"model\":\"LVGL MQTT kiosk\","
                               "\"sw_version\":\"" KIOSK_VERSION "\"}";
    const std::string base = config_.ha_discovery_prefix + "/";
    const std::string status = json_escape(status_topic_);
    const std::string page = json_escape(page_topic_);

    publish(base + "binary_sensor/" + config_.mqtt_client_id + "/status/config",
            "{\"name\":\"Status\",\"unique_id\":\"" + id + "_status\",\"state_topic\":\"" + status +
                "\",\"payload_on\":\"online\",\"payload_off\":\"offline\",\"device_class\":\"connectivity\"," +
                device + "}",
            true);

    publish(base + "number/" + config_.mqtt_client_id + "/page/config",
            "{\"name\":\"Page\",\"unique_id\":\"" + id + "_page\",\"state_topic\":\"" + page +
                "\",\"command_topic\":\"" + json_escape(cmd_page_topic_) + "\",\"availability_topic\":\"" + status +
                "\",\"min\":1,\"max\":" + std::to_string(page_count_) +
                ",\"step\":1,\"mode\":\"box\",\"icon\":\"mdi:tablet-dashboard\"," + device + "}",
            true);
}

void MqttClient::on_connect(mosquitto* mosq, void* self_ptr, int rc) {
    auto* self = static_cast<MqttClient*>(self_ptr);
    if (rc != 0) {
        std::fprintf(stderr, "mqtt: broker refused the connection (%s)\n", mosquitto_connack_string(rc));
        {
            std::lock_guard<std::mutex> lock(self->error_mutex_);
            self->last_error_ = mosquitto_connack_string(rc);
        }
        self->store_.set_link(LinkState::Offline);
        return;
    }
    {
        std::lock_guard<std::mutex> lock(self->error_mutex_);
        self->last_error_.clear();
    }
    std::fprintf(stderr, "mqtt: connected to %s:%d\n", self->config_.mqtt_host.c_str(), self->config_.mqtt_port);
    mosquitto_subscribe(mosq, nullptr, (self->state_prefix_ + "#").c_str(), 0);
    if (!self->probe_) {
        mosquitto_subscribe(mosq, nullptr, self->cmd_page_topic_.c_str(), 0);
        self->publish(self->status_topic_, "online", true);
        if (self->last_page_ > 0) self->publish(self->page_topic_, std::to_string(self->last_page_), true);
        if (self->config_.ha_discovery) self->publish_discovery();
    }
    self->store_.set_link(LinkState::Online);
}

void MqttClient::on_disconnect(mosquitto*, void* self_ptr, int rc) {
    auto* self = static_cast<MqttClient*>(self_ptr);
    if (rc != 0) std::fprintf(stderr, "mqtt: connection lost (%s), reconnecting\n", mosquitto_strerror(rc));
    self->store_.set_link(LinkState::Offline);
}

void MqttClient::on_message(mosquitto*, void* self_ptr, const mosquitto_message* message) {
    auto* self = static_cast<MqttClient*>(self_ptr);
    const std::string topic = message->topic ? message->topic : "";
    const std::string payload(message->payload ? static_cast<const char*>(message->payload) : "",
                              message->payload ? static_cast<size_t>(message->payloadlen) : 0);

    if (topic == self->cmd_page_topic_) {
        if (message->retain) return;  // a stale retained command must not move the UI at start-up
        char* end = nullptr;
        long page = std::strtol(payload.c_str(), &end, 10);
        if (end != payload.c_str()) self->store_.request_page(static_cast<int>(page));
        return;
    }
    if (topic.compare(0, self->state_prefix_.size(), self->state_prefix_) == 0) {
        const std::string key = topic.substr(self->state_prefix_.size());
        if (!key.empty()) self->store_.set_payload(key, payload);
    }
}
