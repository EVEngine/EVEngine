# Helpers for building native plugins against a target-platform EVEngine SDK.
# Plugins are SHARED libraries loaded by eve.plugins.load; they do not link libeve.

function(add_eve_plugin _eve_plugin_name)
    cmake_parse_arguments(_EVE_P "" "" "SOURCES;INCLUDE_DIRS;LIBRARIES" ${ARGN})
    if(NOT _EVE_P_SOURCES)
        message(FATAL_ERROR "add_eve_plugin(${_eve_plugin_name}): SOURCES required")
    endif()
    if(NOT EVENGINE_ROOT)
        message(FATAL_ERROR "add_eve_plugin: EVENGINE_ROOT unset (call find_package(EVEngine) first)")
    endif()

    add_library(${_eve_plugin_name} SHARED ${_EVE_P_SOURCES})
    target_compile_features(${_eve_plugin_name} PUBLIC cxx_std_20)
    target_compile_definitions(${_eve_plugin_name} PRIVATE EVENGINE_PLUGIN=1)
    target_include_directories(${_eve_plugin_name} PRIVATE
        "${EVENGINE_INCLUDE_DIR}"
        "${EVENGINE_THIRD_PARTY_INCLUDE_DIR}"
        ${_EVE_P_INCLUDE_DIRS}
    )

    if(WIN32)
        # Link against the import library generated from eve.exe exports.
        if(EXISTS "${EVENGINE_LIB_DIR}/eve.lib")
            target_link_libraries(${_eve_plugin_name} PRIVATE "${EVENGINE_LIB_DIR}/eve.lib")
        elseif(EXISTS "${EVENGINE_LIB_DIR}/eve.dll.a")
            target_link_libraries(${_eve_plugin_name} PRIVATE "${EVENGINE_LIB_DIR}/eve.dll.a")
        else()
            message(WARNING "add_eve_plugin: eve import library not found under ${EVENGINE_LIB_DIR}")
        endif()
    elseif(APPLE)
        if(EVENGINE_TARGET_PLATFORM STREQUAL "macosx")
            set_target_properties(${_eve_plugin_name} PROPERTIES
                OSX_ARCHITECTURES "${EVENGINE_TARGET_ARCHITECTURE}")
        endif()
        # Resolve ModuleManager etc. from the host at load time.
        target_link_options(${_eve_plugin_name} PRIVATE
            "LINKER:-undefined,dynamic_lookup"
        )
    endif()
    # Linux / Android: leave host symbols undefined; resolved when eve dlopens the plugin.

    if(_EVE_P_LIBRARIES)
        target_link_libraries(${_eve_plugin_name} PRIVATE ${_EVE_P_LIBRARIES})
    endif()

    set_target_properties(${_eve_plugin_name} PROPERTIES
        PREFIX ""
        OUTPUT_NAME "${_eve_plugin_name}"
        # Only explicit EVE_PLUGIN_EXPORT entry points are public. Isolate C++ symbols and template statics
        # between resident generations; host API declarations keep their exports.
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN YES
    )
endfunction()

# Produce an unpacked, integrity-described package for `eve plugin add --from`.
# This is an explicit build target; it never installs into a game or runs code.
# RUNTIME_FILES declares flat, absolute runtime dependency files beside the entry.
function(eve_package_plugin _eve_target)
    cmake_parse_arguments(_EVE_PACKAGE "SESSION" "ID;VERSION;CONFIG_CONTRACT;DEFAULT_CONFIG" "RUNTIME_FILES" ${ARGN})
    foreach(_eve_required ID VERSION CONFIG_CONTRACT DEFAULT_CONFIG)
        if(NOT _EVE_PACKAGE_${_eve_required})
            message(FATAL_ERROR "eve_package_plugin: ${_eve_required} is required")
        endif()
    endforeach()
    if(NOT TARGET ${_eve_target})
        message(FATAL_ERROR "eve_package_plugin: unknown target ${_eve_target}")
    endif()
    set(_eve_sdk_identity "${EVENGINE_ROOT}/share/eve/PLUGIN_SDK.json")
    if(NOT EXISTS "${_eve_sdk_identity}")
        message(FATAL_ERROR "eve_package_plugin requires an SDK containing PLUGIN_SDK.json")
    endif()
    get_filename_component(_eve_contract "${_EVE_PACKAGE_CONFIG_CONTRACT}" ABSOLUTE)
    get_filename_component(_eve_defaults "${_EVE_PACKAGE_DEFAULT_CONFIG}" ABSOLUTE)
    add_custom_target(${_eve_target}_package
        COMMAND "${CMAKE_COMMAND}"
            "-DEVE_PLUGIN_BINARY=$<TARGET_FILE:${_eve_target}>"
            "-DEVE_PLUGIN_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/${_eve_target}-package/$<CONFIG>"
            "-DEVE_PLUGIN_ID=${_EVE_PACKAGE_ID}"
            "-DEVE_PLUGIN_VERSION=${_EVE_PACKAGE_VERSION}"
            "-DEVE_PLUGIN_SDK=${_eve_sdk_identity}"
            "-DEVE_PLUGIN_CONFIGURATION=$<CONFIG>"
            "-DEVE_PLUGIN_SESSION=${_EVE_PACKAGE_SESSION}"
            "-DEVE_PLUGIN_RUNTIME_FILES=${_EVE_PACKAGE_RUNTIME_FILES}"
            "-DEVE_PLUGIN_CONTRACT=${_eve_contract}"
            "-DEVE_PLUGIN_DEFAULTS=${_eve_defaults}"
            -P "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/EVEnginePluginPackage.cmake"
        DEPENDS ${_eve_target} ${_EVE_PACKAGE_RUNTIME_FILES} "${_eve_contract}" "${_eve_defaults}" "${_eve_sdk_identity}"
        VERBATIM)
endfunction()
