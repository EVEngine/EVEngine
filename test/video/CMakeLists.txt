cmake_minimum_required(VERSION 3.21)
project(VideoContract LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
get_filename_component(EVE_ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
add_subdirectory("${EVE_ROOT}/external/zeroerr" zeroerr)
target_compile_definitions(zeroerr PRIVATE ZEROERR_NO_MAIN)
set(VIDEO_CONTRACT_LINKAGE STATIC CACHE STRING "Focused contract library linkage: STATIC or SHARED")
add_library(video_contract_core ${VIDEO_CONTRACT_LINKAGE}
  "${EVE_ROOT}/src/engine/common/Diagnostic.cpp"
  "${EVE_ROOT}/src/engine/common/Status.cpp"
  "${EVE_ROOT}/src/engine/common/Result.cpp"
  "${EVE_ROOT}/src/modules/video/VideoPlayer.cpp"
  "${EVE_ROOT}/src/modules/video/VideoDecode.cpp"
  "${EVE_ROOT}/src/modules/video/VideoAudio.cpp")
target_include_directories(video_contract_core PUBLIC
  "${EVE_ROOT}/src/engine" "${EVE_ROOT}/src/modules"
  "${EVE_ROOT}/external/zeroerr/include")
target_link_libraries(video_contract_core PUBLIC zeroerr)
include("${EVE_ROOT}/cmake/video_codecs.cmake")
eve_link_video_codecs(video_contract_core)
set(VIDEO_SDL_PREFIX "" CACHE PATH "SDL2 development prefix for standalone video tests")
find_path(VIDEO_SDL_INCLUDE SDL2/SDL.h HINTS "${VIDEO_SDL_PREFIX}/include" REQUIRED)
find_library(VIDEO_SDL_LIBRARY NAMES SDL2d SDL2 HINTS "${VIDEO_SDL_PREFIX}/lib" REQUIRED)
target_include_directories(video_contract_core SYSTEM PRIVATE "${VIDEO_SDL_INCLUDE}")
target_link_libraries(video_contract_core PRIVATE "${VIDEO_SDL_LIBRARY}")
if(WIN32)
  file(GLOB _video_sdl_runtime "${VIDEO_SDL_PREFIX}/bin/SDL2*.dll")
  if(_video_sdl_runtime)
    file(COPY ${_video_sdl_runtime} DESTINATION "${CMAKE_BINARY_DIR}")
  endif()
endif()
if(VIDEO_CONTRACT_LINKAGE STREQUAL "SHARED")
  target_compile_definitions(video_contract_core PRIVATE
    EVENGINE_EXPORTS_FOUNDATION EVENGINE_EXPORTS_BACKENDS)
  target_compile_definitions(video_contract_core PUBLIC EVENGINE_MODULE_DLL)
endif()
add_executable(video_contract video_contract_main.cpp "${EVE_ROOT}/test/integration/video-playback/VideoPlayback.cpp")
target_link_libraries(video_contract PRIVATE video_contract_core)
if(MSVC)
  # Match cmake/compiler_options.cmake's STL DLL-interface policy.
  target_compile_options(video_contract_core PRIVATE /W4 /WX /wd4251 /wd4275 /utf-8 /EHsc)
  target_compile_options(video_contract PRIVATE /W4 /WX /wd4251 /wd4275 /utf-8 /EHsc)
endif()
enable_testing()
add_test(NAME video.contract COMMAND video_contract)
set_tests_properties(video.contract PROPERTIES ENVIRONMENT "SDL_AUDIODRIVER=dummy")
add_executable(video_device_failure video_device_failure.cpp)
target_link_libraries(video_device_failure PRIVATE video_contract_core)
if(MSVC)
  target_compile_options(video_device_failure PRIVATE /W4 /WX /wd4251 /wd4275 /utf-8 /EHsc)
endif()
add_test(NAME video.device_failure COMMAND ${CMAKE_COMMAND} -E env
  SDL_AUDIODRIVER=evengine_nonexistent_driver $<TARGET_FILE:video_device_failure>)

# Optional real-engine VM composition probe. The CPU contract above remains
# independently linkable without any engine group or graphics dependency.
set(VIDEO_HOST_BUILD "" CACHE PATH "Existing SHARED engine build for the script contract")
set(VIDEO_HOST_PREFIX "" CACHE PATH "That engine's prebuilt dependency prefix")
if(VIDEO_HOST_BUILD AND VIDEO_HOST_PREFIX)
  add_executable(video_script_contract video_contract_main.cpp "${EVE_ROOT}/test/integration/video-playback/VideoBindings.cpp")
  target_include_directories(video_script_contract PRIVATE
    "${EVE_ROOT}/src/engine" "${EVE_ROOT}/src/modules"
    "${VIDEO_HOST_BUILD}/generated/simplesquirrel" "${VIDEO_HOST_PREFIX}/include")
  target_compile_definitions(video_script_contract PRIVATE EVENGINE_MODULE_DLL)
  target_link_libraries(video_script_contract PRIVATE zeroerr
    "${VIDEO_HOST_BUILD}/EVBackends.lib" "${VIDEO_HOST_BUILD}/EVPlatform.lib"
    "${VIDEO_HOST_BUILD}/EVFoundation.lib"
    "${VIDEO_HOST_PREFIX}/lib/simplesquirrel_staticmdd.lib"
    "${VIDEO_HOST_PREFIX}/lib/squirrel_staticmdd.lib"
    "${VIDEO_HOST_PREFIX}/lib/sqstdlib_staticmdd.lib")
  if(MSVC)
    target_compile_options(video_script_contract PRIVATE /W4 /WX /wd4251 /wd4275 /wd4100 /utf-8 /EHsc)
  endif()
  add_test(NAME video.script COMMAND ${CMAKE_COMMAND} -E env
    "PATH=${VIDEO_HOST_BUILD};${VIDEO_HOST_PREFIX}/bin;$ENV{PATH}"
    $<TARGET_FILE:video_script_contract>)
endif()
