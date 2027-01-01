# Select the UTF-8 cl wrapper before project() identifies the compiler. Changing
# the compiler afterwards makes CMake delete the cache, including profile and
# dependency options supplied on the command line during a first configure.
if(NOT CMAKE_HOST_WIN32 OR NOT CMAKE_GENERATOR MATCHES "Ninja"
   OR CMAKE_TOOLCHAIN_FILE OR DEFINED ENV{CMAKE_TOOLCHAIN_FILE}
   OR _eve_ccache_enabled)
    return()
endif()

foreach(_eve_lang IN ITEMS C CXX)
    set(_eve_requested_compiler "${CMAKE_${_eve_lang}_COMPILER}")
    if(NOT _eve_requested_compiler)
        if(_eve_lang STREQUAL "C")
            set(_eve_requested_compiler "$ENV{CC}")
        else()
            set(_eve_requested_compiler "$ENV{CXX}")
        endif()
    endif()
    if(NOT _eve_requested_compiler)
        find_program(_eve_native_cl NAMES cl)
        set(_eve_requested_compiler "${_eve_native_cl}")
    endif()
    get_filename_component(_eve_compiler_name "${_eve_requested_compiler}" NAME)
    if(_eve_compiler_name MATCHES "^cl(\\.exe)?$")
        set(CMAKE_${_eve_lang}_COMPILER "${CMAKE_CURRENT_LIST_DIR}/msvc-cl.cmd"
            CACHE FILEPATH "MSVC cl UTF-8 /showIncludes wrapper" FORCE)
    endif()
endforeach()
