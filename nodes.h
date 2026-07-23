#pragma once
#include <vector>
#include <string>

struct NodeInfo {
    std::string id;
    std::string host;
    int port;
};

// Hardcoded cluster membership for now.
// Later stages will make this dynamic (nodes joining/leaving live).
inline std::vector<NodeInfo> getClusterNodes() {
    return {
        {"NodeA", "127.0.0.1", 9001},
        {"NodeB", "127.0.0.1", 9002},
        {"NodeC", "127.0.0.1", 9003}
    };
}
