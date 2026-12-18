# Plugin-owned domain tests compile canonical engine foundations, not a second
# Result/Value implementation. The official adapter is built separately above.
if(NOT EXISTS "${EVE_STEAM_TEST_ENGINE_SOURCE}/src/engine/common/Value.cpp")
    message(FATAL_ERROR "Set EVE_STEAM_TEST_ENGINE_SOURCE to the matching engine source checkout")
endif()
set(BUILD_TEST OFF CACHE BOOL "" FORCE)
add_subdirectory("${EVE_STEAM_TEST_ENGINE_SOURCE}/external/zeroerr" zeroerr)
set(_common "${EVE_STEAM_TEST_ENGINE_SOURCE}/src/engine/common")
add_executable(steam_tests SteamCoreTests.cpp ../SteamCore.cpp
    "${_common}/Value.cpp" "${_common}/Json.cpp" "${_common}/Status.cpp"
    "${_common}/Diagnostic.cpp" "${_common}/Result.cpp" "${_common}/Subscription.cpp")
target_compile_features(steam_tests PRIVATE cxx_std_20)
target_include_directories(steam_tests PRIVATE .. "${EVE_STEAM_TEST_ENGINE_SOURCE}/src/engine")
target_link_libraries(steam_tests PRIVATE zeroerr)
option(EVE_STEAM_SANITIZERS "Run plugin domain tests under ASan/UBSan" OFF)
if(EVE_STEAM_SANITIZERS AND NOT MSVC)
    target_compile_options(steam_tests PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(steam_tests PRIVATE -fsanitize=address,undefined)
endif()
enable_testing()
# Literal cases stay in this one cohesive plugin-owned source. Derive CTest
# registrations from it rather than maintaining a second list of case names.
include("${EVE_STEAM_TEST_ENGINE_SOURCE}/cmake/TestLevels.cmake")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/SteamCoreTests.cpp")
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/SteamCoreTests.cpp" _steam_cases REGEX "^TEST_CASE\\(\"")
foreach(_steam_case IN LISTS _steam_cases)
    string(REGEX MATCH "^TEST_CASE\\(\"([^\"]+)\"" _steam_match "${_steam_case}")
    set(_steam_name "${CMAKE_MATCH_1}")
    eve_test_regex_literal("${_steam_name}" _steam_literal)
    add_test(NAME "${_steam_name}" COMMAND steam_tests "--testcase=^${_steam_literal}$")
    set_tests_properties("${_steam_name}" PROPERTIES LABELS "steam;unit"
        FAIL_REGULAR_EXPRESSION "(WARN|ERROR) Assertion Failed")
endforeach()

# Use the exact production binding/Core sources with a clearly named local
# backend fixture to verify live-VM operation payloads without remote writes.
add_eve_plugin(steam_contract_fixture SOURCES ../SteamCore.cpp ../SteamPlugin.cpp SteamBindingFixture.cpp
    INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_include_directories(steam_contract_fixture SYSTEM PRIVATE "${EVENGINE_THIRD_PARTY_INCLUDE_DIR}")
eve_package_plugin(steam_contract_fixture SESSION ID steam-contract-fixture VERSION 0.1.0
    CONFIG_CONTRACT "${CMAKE_CURRENT_SOURCE_DIR}/../plugin-config-contract.json"
    DEFAULT_CONFIG "${CMAKE_CURRENT_SOURCE_DIR}/../plugin-default-config.json")
