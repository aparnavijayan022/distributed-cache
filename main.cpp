#include <iostream>
#include <thread>
#include <chrono>
#include "cache.h"

int main() {
    Cache cache;

    // Test 1: basic set/get
    cache.set("name", "Yatin");
    auto result = cache.get("name");
    if (result.has_value()) {
        std::cout << "Test 1 - get('name'): " << result.value() << std::endl;
    } else {
        std::cout << "Test 1 - FAILED: key not found" << std::endl;
    }

    // Test 2: get a key that doesn't exist
    auto missing = cache.get("doesNotExist");
    std::cout << "Test 2 - get('doesNotExist'): "
              << (missing.has_value() ? missing.value() : "not found (correct!)")
              << std::endl;

    // Test 3: TTL expiry
    cache.set("tempKey", "I will expire", 2); // expires in 2 seconds
    std::cout << "Test 3 - immediately after set: "
              << cache.get("tempKey").value_or("not found") << std::endl;

    std::cout << "Waiting 3 seconds for expiry..." << std::endl;
    std::this_thread::sleep_for(std::chrono::seconds(3));

    auto expired = cache.get("tempKey");
    std::cout << "Test 3 - after 3 seconds: "
              << (expired.has_value() ? expired.value() : "expired (correct!)")
              << std::endl;

    // Test 4: delete
    cache.set("toDelete", "bye");
    cache.remove("toDelete");
    auto deleted = cache.get("toDelete");
    std::cout << "Test 4 - after delete: "
              << (deleted.has_value() ? deleted.value() : "not found (correct!)")
              << std::endl;

    return 0;
}
