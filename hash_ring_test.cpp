#include <iostream>
#include <map>
#include <vector>
#include <string>
#include "hash_ring.h"

int main() {
    HashRing ring;
    ring.addNode("NodeA");
    ring.addNode("NodeB");
    ring.addNode("NodeC");

    // Generate 10,000 sample keys and see how they distribute
    const int NUM_KEYS = 10000;
    std::map<std::string, int> before_counts;

    // Also remember which node each key mapped to, so we can compare later
    std::vector<std::string> keys;
    std::map<std::string, std::string> before_assignment;

    for (int i = 0; i < NUM_KEYS; i++) {
        std::string key = "key" + std::to_string(i);
        keys.push_back(key);
        std::string node = ring.getNode(key);
        before_counts[node]++;
        before_assignment[key] = node;
    }

    std::cout << "=== Distribution across 3 nodes ===" << std::endl;
    for (auto& [node, count] : before_counts) {
        std::cout << node << ": " << count << " keys ("
                  << (100.0 * count / NUM_KEYS) << "%)" << std::endl;
    }

    // Now add a 4th node and see how many keys move
    ring.addNode("NodeD");

    int moved = 0;
    for (const auto& key : keys) {
        std::string new_node = ring.getNode(key);
        if (new_node != before_assignment[key]) {
            moved++;
        }
    }

    std::cout << "\n=== After adding NodeD ===" << std::endl;
    std::cout << moved << " out of " << NUM_KEYS << " keys moved ("
              << (100.0 * moved / NUM_KEYS) << "%)" << std::endl;
    std::cout << "(Ideally close to 25%, since a 4th node should take roughly "
              << "1/4 of the keys, not disrupt everything)" << std::endl;

    return 0;
}
