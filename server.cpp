#include <boost/asio.hpp>
#include <iostream>
#include <sstream>
#include <thread>
#include <chrono>
#include <mutex>
#include <map>
#include "cache.h"
#include "hash_ring.h"
#include "nodes.h"

using boost::asio::ip::tcp;

Cache cache;
HashRing ring;
std::string my_node_id;
std::vector<NodeInfo> cluster;
const int REPLICATION_FACTOR = 2;

std::mutex health_mutex;
std::map<std::string, bool> node_alive;

void setNodeAlive(const std::string& node_id, bool alive) {
    std::lock_guard<std::mutex> lock(health_mutex);
    bool was_alive = node_alive[node_id];
    node_alive[node_id] = alive;
    if (was_alive != alive) {
        std::cout << "[HEALTH] " << node_id << " is now "
                  << (alive ? "UP" : "DOWN") << std::endl;
    }
}

bool isNodeAlive(const std::string& node_id) {
    std::lock_guard<std::mutex> lock(health_mutex);
    auto it = node_alive.find(node_id);
    return it == node_alive.end() ? true : it->second;
}

std::string sendToNode(const std::string& target_node_id, const std::string& command_line) {
    for (const auto& node : cluster) {
        if (node.id == target_node_id) {
            try {
                boost::asio::io_context io_context;
                tcp::socket socket(io_context);
                tcp::resolver resolver(io_context);
                boost::asio::connect(socket, resolver.resolve(node.host, std::to_string(node.port)));

                std::string msg = command_line + "\n";
                boost::asio::write(socket, boost::asio::buffer(msg));

                boost::asio::streambuf buffer;
                boost::asio::read_until(socket, buffer, "\n");
                std::istream input_stream(&buffer);
                std::string response;
                std::getline(input_stream, response);
                return response;
            } catch (std::exception& e) {
                return "";
            }
        }
    }
    return "";
}

void replicateWrite(const std::string& key, const std::string& internal_command_line) {
    auto responsible = ring.getNodes(key, REPLICATION_FACTOR);
    for (const auto& node_id : responsible) {
        if (node_id != my_node_id) {
            sendToNode(node_id, internal_command_line);
        }
    }
}

void heartbeatLoop() {
    while (true) {
        for (const auto& node : cluster) {
            if (node.id == my_node_id) continue;
            std::string response = sendToNode(node.id, "PING");
            setNodeAlive(node.id, response == "PONG");
        }
        std::this_thread::sleep_for(std::chrono::seconds(2));
    }
}

// On startup, pull data from peers for any key we are now responsible for.
void syncOnStartup() {
    std::cout << "[SYNC] Starting catch-up sync from peers..." << std::endl;
    int imported = 0;

    for (const auto& node : cluster) {
        if (node.id == my_node_id) continue;

        std::string dump = sendToNode(node.id, "SYNC_DUMP");
        if (dump.empty() || dump == "EMPTY") continue;

        std::istringstream iss(dump);
        std::string pair;
        while (iss >> pair) {
            auto eq_pos = pair.find('=');
            if (eq_pos == std::string::npos) continue;
            std::string key = pair.substr(0, eq_pos);
            std::string value = pair.substr(eq_pos + 1);

            auto responsible = ring.getNodes(key, REPLICATION_FACTOR);
            bool i_am_responsible = false;
            for (const auto& r : responsible) {
                if (r == my_node_id) { i_am_responsible = true; break; }
            }

            if (i_am_responsible) {
                cache.set(key, value);
                imported++;
            }
        }
    }
    std::cout << "[SYNC] Catch-up complete. Imported " << imported << " keys." << std::endl;
}

void handle_client(tcp::socket socket) {
    std::cout << "Client connected!" << std::endl;
    boost::asio::streambuf buffer;

    while (true) {
        boost::system::error_code error;
        boost::asio::read_until(socket, buffer, "\n", error);
        if (error) {
            std::cout << "Client disconnected." << std::endl;
            break;
        }

        std::istream input_stream(&buffer);
        std::string line;
        std::getline(input_stream, line);

        std::istringstream iss(line);
        std::string command, key, value;
        iss >> command >> key;

        std::string response;

        if (command == "PING") {
            response = "PONG";
        } else if (command == "STATUS") {
            std::lock_guard<std::mutex> lock(health_mutex);
            response = "";
            for (const auto& node : cluster) {
                if (node.id == my_node_id) continue;
                bool alive = node_alive.count(node.id) ? node_alive[node.id] : true;
                response += node.id + "=" + (alive ? "UP" : "DOWN") + " ";
            }
            if (response.empty()) response = "no other nodes tracked yet";
        } else if (command == "SYNC_DUMP") {
            auto entries = cache.getAllEntries();
            std::ostringstream oss;
            for (auto& e : entries) {
                oss << e.first << "=" << e.second << " ";
            }
            response = oss.str();
            if (response.empty()) response = "EMPTY";
        }  else if (command == "REPL_SET") {
            iss >> value;
            int ttl = 0;
            iss >> ttl;
            cache.set(key, value, ttl);
            std::cout << "[REPLICA] Received REPL_SET for key=" << key << " value=" << value << " ttl=" << ttl << std::endl;
            response = "OK";
        } else if (command == "REPL_DEL") {
            response = cache.remove(key) ? "OK" : "NOT_FOUND";
        } else if (command == "SET" || command == "GET" || command == "DEL") {
            auto responsible = ring.getNodes(key, REPLICATION_FACTOR);

            std::string target = "";
            for (const auto& node_id : responsible) {
                if (node_id == my_node_id || isNodeAlive(node_id)) {
                    target = node_id;
                    break;
                }
            }

            if (target.empty()) {
                response = "ERROR all responsible nodes are down";
            } else if (target == my_node_id) {
                if (command == "SET") {
                    iss >> value;
                    int ttl = 0;
                    iss >> ttl; // optional; defaults to 0 if not provided
                    cache.set(key, value, ttl);
                    replicateWrite(key, "REPL_SET " + key + " " + value + " " + std::to_string(ttl));
                    response = "OK";
                } else if (command == "GET") {
                    auto result = cache.get(key);
                    response = result.has_value() ? result.value() : "NOT_FOUND";
                } else if (command == "DEL") {
                    bool removed = cache.remove(key);
                    replicateWrite(key, "REPL_DEL " + key);
                    response = removed ? "OK" : "NOT_FOUND";
                }
            } else {
                response = sendToNode(target, line);
                if (response.empty()) response = "ERROR node unreachable";
            }
        } else {
            response = "ERROR unknown command";
        }

        response += "\n";
        boost::system::error_code write_error;
        boost::asio::write(socket, boost::asio::buffer(response), write_error);
        if (write_error) {
            std::cout << "Client disconnected." << std::endl;
            break;
        }
    }
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "Usage: ./server <NodeID>  (e.g. ./server NodeA)" << std::endl;
        return 1;
    }
    my_node_id = argv[1];
    cluster = getClusterNodes();

    int my_port = -1;
    for (const auto& node : cluster) {
        ring.addNode(node.id);
        if (node.id == my_node_id) {
            my_port = node.port;
        }
    }

    if (my_port == -1) {
        std::cerr << "Unknown node id: " << my_node_id << std::endl;
        return 1;
    }

    syncOnStartup();

    std::thread(heartbeatLoop).detach();

    try {
        boost::asio::io_context io_context;
        tcp::acceptor acceptor(io_context, tcp::endpoint(tcp::v4(), my_port));

        std::cout << my_node_id << " listening on port " << my_port << "..." << std::endl;

        while (true) {
            tcp::socket socket(io_context);
            acceptor.accept(socket);
            std::thread(handle_client, std::move(socket)).detach();
        }
    } catch (std::exception& e) {
        std::cerr << "Exception: " << e.what() << std::endl;
    }

    return 0;
}
