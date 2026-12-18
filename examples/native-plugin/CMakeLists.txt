cmake_minimum_required(VERSION 3.21)
project(eve_hello_plugin LANGUAGES CXX)

# Point at a target-platform SDK, e.g.:
#   cmake -B build -DEVEngine_DIR=/path/to/dist/eve-sdk/macosx-debug/cmake
find_package(EVEngine REQUIRED)

add_eve_plugin(hello_plugin SOURCES hello_plugin.cpp)
if(MSVC)
    target_compile_options(hello_plugin PRIVATE /utf-8 /EHsc)
endif()

# Explicit opt-in: older SDKs continue to support the manual loader example.
option(HELLO_PACKAGE_PLUGIN "Build a project-plugin package with a current SDK" OFF)
if(HELLO_PACKAGE_PLUGIN)
    eve_package_plugin(hello_plugin SESSION ID hello-plugin VERSION 1.0.0
        CONFIG_CONTRACT "${CMAKE_CURRENT_SOURCE_DIR}/plugin-config-contract.json"
        DEFAULT_CONFIG "${CMAKE_CURRENT_SOURCE_DIR}/plugin-default-config.json")
endif()
