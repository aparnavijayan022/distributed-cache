#pragma once
#include <map>
#include <string>
#include <vector>
#include <functional>
#include <algorithm>

class HashRing {
public:
    HashRing(int virtual_nodes = 100) : virtual_nodes_(virtual_nodes) {}

    void addNode(const std::string& node) {
        for (int i = 0; i < virtual_nodes_; i++) {
            std::string virtual_key = node + "#" + std::to_string(i);
            size_t hash = hash_fn_(virtual_key);
            ring_[hash] = node;
        }
    }

    void removeNode(const std::string& node) {
        for (int i = 0; i < virtual_nodes_; i++) {
            std::string virtual_key = node + "#" + std::to_string(i);
            size_t hash = hash_fn_(virtual_key);
            ring_.erase(hash);
        }
    }

    // Primary owner of a key (walk clockwise, first hit)
    std::string getNode(const std::string& key) {
        auto nodes = getNodes(key, 1);
        return nodes.empty() ? "" : nodes[0];
    }

    // Returns up to `count` DISTINCT real nodes responsible for this key,
    // starting from the primary and continuing clockwise.
    // Index 0 = primary, index 1 = first replica, etc.
    std::vector<std::string> getNodes(const std::string& key, int count) {
        std::vector<std::string> result;
        if (ring_.empty()) return result;

        size_t hash = hash_fn_(key);
        auto it = ring_.upper_bound(hash);
        if (it == ring_.end()) it = ring_.begin();

        auto start = it;
        do {
            if (std::find(result.begin(), result.end(), it->second) == result.end()) {
                result.push_back(it->second);
            }
            ++it;
            if (it == ring_.end()) it = ring_.begin();
        } while ((int)result.size() < count && it != start);

        return result;
    }

private:
    int virtual_nodes_;
    std::map<size_t, std::string> ring_;
    std::hash<std::string> hash_fn_;
};
