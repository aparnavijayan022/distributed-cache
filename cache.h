#pragma once
#include <unordered_map>
#include <string>
#include <mutex>
#include <chrono>
#include <optional>
#include <vector>

class Cache {
public:
    // Store a key-value pair, with an optional expiry time in seconds.
    // ttl_seconds = 0 means "never expires"
    void set(const std::string& key, const std::string& value, int ttl_seconds = 0) {
        std::lock_guard<std::mutex> lock(mutex_);
        Entry entry;
        entry.value = value;
        if (ttl_seconds > 0) {
            entry.expiry = std::chrono::steady_clock::now() + std::chrono::seconds(ttl_seconds);
        } else {
            entry.expiry = std::nullopt;
        }
        data_[key] = entry;
    }

    // Retrieve a value. Returns std::nullopt if missing or expired.
    std::optional<std::string> get(const std::string& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = data_.find(key);
        if (it == data_.end()) {
            return std::nullopt; // key doesn't exist
        }
        if (it->second.expiry.has_value() &&
            std::chrono::steady_clock::now() > it->second.expiry.value()) {
            data_.erase(it); // expired -> clean it up (lazy expiry)
            return std::nullopt;
        }
        return it->second.value;
    }

    // Delete a key. Returns true if it existed.
    bool remove(const std::string& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        return data_.erase(key) > 0;
    }
    // Returns a snapshot of all current, non-expired key-value pairs.
    std::vector<std::pair<std::string, std::string>> getAllEntries() {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<std::pair<std::string, std::string>> result;
        auto now = std::chrono::steady_clock::now();
        for (auto it = data_.begin(); it != data_.end(); ) {
            if (it->second.expiry.has_value() && now > it->second.expiry.value()) {
                it = data_.erase(it);
            } else {
                result.push_back({it->first, it->second.value});
                ++it;
            }
        }
        return result;
    }

private:
    struct Entry {
        std::string value;
        std::optional<std::chrono::steady_clock::time_point> expiry;
    };

    std::unordered_map<std::string, Entry> data_;
    std::mutex mutex_;
};
