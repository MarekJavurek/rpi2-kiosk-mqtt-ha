#include "data_store.h"

#include <cmath>
#include <cstdlib>

void DataStore::set_payload(const std::string& key, const std::string& payload) {
    // Trim whitespace, then require the whole payload to be a finite number.
    size_t begin = payload.find_first_not_of(" \t\r\n");
    size_t end = payload.find_last_not_of(" \t\r\n");
    if (begin == std::string::npos) {
        erase(key);
        return;
    }
    std::string text = payload.substr(begin, end - begin + 1);
    char* stop = nullptr;
    double value = std::strtod(text.c_str(), &stop);
    if (stop == text.c_str() || *stop != '\0' || !std::isfinite(value)) {
        erase(key);
        return;
    }
    set_number(key, value);
}

void DataStore::set_number(const std::string& key, double value) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = values_.find(key);
    if (it != values_.end() && it->second == value) return;
    values_[key] = value;
    version_.fetch_add(1, std::memory_order_relaxed);
}

void DataStore::erase(const std::string& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (values_.erase(key)) version_.fetch_add(1, std::memory_order_relaxed);
}

void DataStore::set_link(LinkState state) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (link_ == state) return;
    link_ = state;
    version_.fetch_add(1, std::memory_order_relaxed);
}

LinkState DataStore::link() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return link_;
}

void DataStore::request_page(int index) {
    std::lock_guard<std::mutex> lock(mutex_);
    page_request_ = index;
    version_.fetch_add(1, std::memory_order_relaxed);
}

std::optional<int> DataStore::take_page_request() {
    std::lock_guard<std::mutex> lock(mutex_);
    std::optional<int> request = page_request_;
    page_request_.reset();
    return request;
}

Data DataStore::snapshot() const {
    std::lock_guard<std::mutex> lock(mutex_);
    Data data;
    data.values = values_;
    data.link = link_;
    return data;
}
