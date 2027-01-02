# A prebuilt static-only SDL archive cannot be shared across engine DLLs.
function(eve_validate_prebuilt_sdl_runtime prefix)
    if(WIN32 AND EVENGINE_MODULE_LINKAGE STREQUAL "SHARED"
       AND NOT CMAKE_SYSTEM_NAME STREQUAL "Emscripten")
        if(CMAKE_BUILD_TYPE STREQUAL "Debug")
            set(_sdl_name SDL2d)
        else()
            set(_sdl_name SDL2md)
        endif()
        if(NOT EXISTS "${prefix}/bin/${_sdl_name}.dll"
           OR NOT EXISTS "${prefix}/lib/${_sdl_name}.lib")
            message(FATAL_ERROR
                "SHARED requires one shared SDL runtime, but the prebuilt prefix "
                "has no bin/${_sdl_name}.dll and matching import library: ${prefix}. "
                "Rebuild native dependencies with SDL_SHARED=ON and SDL_STATIC=ON; "
                "a static-only SDL archive duplicates window state across engine DLLs.")
        endif()
    endif()
endfunction()
