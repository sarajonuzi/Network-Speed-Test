cmake_minimum_required(VERSION 3.20)

project(NetworkSpeedTest
    VERSION 1.0.0
    DESCRIPTION "A Windows command-line network speed test utility"
    LANGUAGES CXX
)

add_executable(network_speed_test
    src/main.cpp
    src/http_speed_test.cpp
    src/ping_test.cpp
)

target_compile_features(network_speed_test PRIVATE cxx_std_17)

target_include_directories(network_speed_test PRIVATE
    ${PROJECT_SOURCE_DIR}/include
)

if (MSVC)
    target_compile_options(network_speed_test PRIVATE /W4 /permissive-)
else()
    target_compile_options(network_speed_test PRIVATE -Wall -Wextra -pedantic)
endif()

if (WIN32)
    target_link_libraries(network_speed_test PRIVATE winhttp iphlpapi ws2_32)
else()
    message(FATAL_ERROR "NetworkSpeedTest currently supports Windows only.")
endif()
