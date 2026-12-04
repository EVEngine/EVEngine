include_guard(GLOBAL)

# Native video is an explicit module selection. No codec subprocess, silent
# reduced-format backend, or automatic system-wide installation is used.
function(eve_link_video_codecs target)
  if(NOT TARGET eve_video_ffmpeg)
    set(EVENGINE_FFMPEG_ROOT "" CACHE PATH "FFmpeg development prefix (include, lib and Windows bin)")
    add_library(eve_video_ffmpeg INTERFACE)
    if(NOT EVENGINE_FFMPEG_ROOT)
      find_package(PkgConfig QUIET)
      if(PkgConfig_FOUND)
        pkg_check_modules(EVE_VIDEO_AV QUIET IMPORTED_TARGET
          libavformat>=60 libavcodec>=60 libavutil>=58 libswscale>=7 libswresample>=4)
      endif()
    endif()
    if(TARGET PkgConfig::EVE_VIDEO_AV)
      target_link_libraries(eve_video_ffmpeg INTERFACE PkgConfig::EVE_VIDEO_AV)
    else()
      find_path(_eve_video_headers libavformat/avformat.h
        HINTS "${EVENGINE_FFMPEG_ROOT}/include" NO_CACHE)
      if(NOT _eve_video_headers)
        message(FATAL_ERROR "video requires FFmpeg development libraries. Install libavformat-dev libavcodec-dev libavutil-dev libswscale-dev libswresample-dev, or set EVENGINE_FFMPEG_ROOT to a matching native development prefix.")
      endif()
      target_include_directories(eve_video_ffmpeg SYSTEM INTERFACE "${_eve_video_headers}")
      foreach(_component IN ITEMS avformat avcodec avutil swscale swresample)
        find_library(_eve_video_lib_${_component} NAMES ${_component}
          HINTS "${EVENGINE_FFMPEG_ROOT}/lib" REQUIRED NO_CACHE)
        target_link_libraries(eve_video_ffmpeg INTERFACE "${_eve_video_lib_${_component}}")
      endforeach()
    endif()
    if(WIN32 AND EVENGINE_FFMPEG_ROOT)
      file(GLOB _runtime "${EVENGINE_FFMPEG_ROOT}/bin/avcodec-*.dll"
        "${EVENGINE_FFMPEG_ROOT}/bin/avformat-*.dll" "${EVENGINE_FFMPEG_ROOT}/bin/avutil-*.dll"
        "${EVENGINE_FFMPEG_ROOT}/bin/swscale-*.dll" "${EVENGINE_FFMPEG_ROOT}/bin/swresample-*.dll")
      if(_runtime)
        add_custom_target(eve_video_runtime
          COMMAND ${CMAKE_COMMAND} -E copy_if_different ${_runtime} "${CMAKE_BINARY_DIR}"
          COMMENT "Staging native FFmpeg video runtime" VERBATIM)
        install(FILES ${_runtime} DESTINATION bin)
        if(EXISTS "${EVENGINE_FFMPEG_ROOT}/LICENSE.txt")
          install(FILES "${EVENGINE_FFMPEG_ROOT}/LICENSE.txt" DESTINATION share/licenses/ffmpeg)
        endif()
      endif()
    endif()
  endif()
  target_link_libraries(${target} PRIVATE eve_video_ffmpeg)
  if(TARGET eve_video_runtime)
    add_dependencies(${target} eve_video_runtime)
  endif()
endfunction()
