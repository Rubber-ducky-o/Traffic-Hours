cmake_minimum_required(VERSION 3.20)

project(Traffic_hour)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(googletest
                    URL https://github.com/google/googletest/archive/refs/tags/v1.17.0.zip
                    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)

set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(googletest)

add_executable(Traffic_hour
                src/main.cpp
                src/parser.cpp
                src/Graph.cpp
                src/algorithm.cpp
                src/osm_parser.cpp
                src/traffic_modifier.cpp
                src/graph_cache.cpp
                src/benchmark.cpp
                src/historical_traffic.cpp
                src/road_matching.cpp
                )


target_include_directories(Traffic_hour
                            PRIVATE
                            ${CMAKE_SOURCE_DIR}/include
                            ${CMAKE_SOURCE_DIR}/external/libosmium/libosmium-master/include
                            ${CMAKE_SOURCE_DIR}/external/protozero/include

)

find_package(CURL REQUIRED)
find_package(EXPAT REQUIRED)
find_package(JsonCpp CONFIG REQUIRED)

find_package(ZLIB REQUIRED)
find_package(Threads REQUIRED)

target_link_libraries(
    Traffic_hour
    PRIVATE
    CURL::libcurl
    JsonCpp::JsonCpp
    EXPAT::EXPAT
    ZLIB::ZLIB
    Threads::Threads
)

enable_testing()

add_executable(
    testing
    tests/test_Graph.cpp
    tests/test_algorithms.cpp
    tests/test_parser.cpp
    tests/test_traffic_modifier.cpp

    src/algorithm.cpp
    src/Graph.cpp
    src/parser.cpp
    src/traffic_modifier.cpp
    src/road_matching.cpp
)

target_include_directories(testing PRIVATE ${CMAKE_SOURCE_DIR}/include)

target_link_libraries(
    testing
    PRIVATE
    GTest::gtest_main
    CURL::libcurl
    JsonCpp::JsonCpp

)

include(GoogleTest)
gtest_discover_tests(testing)