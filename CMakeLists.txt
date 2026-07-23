cmake_minimum_required(VERSION 3.10)
project(DistCache)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Boost REQUIRED)
find_package(Threads REQUIRED)

add_executable(server server.cpp)
target_link_libraries(server Threads::Threads)

add_executable(hash_ring_test hash_ring_test.cpp)
