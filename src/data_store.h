#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>

enum class LinkState { Disabled, Demo, Connecting, Online, Offline };

/// Immutable copy of the current values, handed to the UI thread.
struct Data {
    std::unordered_map<std::string, double> values;
    LinkState link = LinkState::Disabled;

    bool has(const std::string& key) const { return values.count(key) != 0; }
    std::optional<double> opt(const std::string& key) const {
        auto it = values.find(key);
        if (it == values.end()) return std::nullopt;
        return it->second;
    }
    double get(const std::string& key, double fallback = 0.0) const {
        auto it = values.find(key);
        return it == values.end() ? fallback : it->second;
    }
};

/// Thread-safe value store shared by the MQTT thread and the UI thread.
/// Keys are the topic suffix after "<prefix>/state/", e.g. "pv_power".
class DataStore {
public:
    /// Parse a payload as a number and store it. Non-numeric payloads such as
    /// "unavailable" remove the key so the UI shows a placeholder.
    void set_payload(const std::string& key, const std::string& payload);
    void set_number(const std::string& key, double value);
    void erase(const std::string& key);

    void set_link(LinkState state);
    LinkState link() const;

    /// Page switch requested over MQTT (<prefix>/cmd/page).
    void request_page(int index);
    std::optional<int> take_page_request();

    /// Incremented on every change; lets the UI skip idle refreshes.
    uint64_t version() const { return version_.load(std::memory_order_relaxed); }

    Data snapshot() const;

private:
    mutable std::mutex mutex_;
    std::unordered_map<std::string, double> values_;
    LinkState link_ = LinkState::Disabled;
    std::optional<int> page_request_;
    std::atomic<uint64_t> version_{0};
};
