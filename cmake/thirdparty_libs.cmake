# Maps the logical third-party groups used in cmake/module_manifest.cmake to the
# actual link names for the current platform and build type.
#
# The link names differ per platform: MSVC gets the md / mdd postfixes the
# third-party ExternalProject was told to use, Emscripten takes SDL2, zlib and
# FreeType
# from ports instead of the vendored trees, and only Windows distinguishes
# debug from release archives.
#
# Previously each platform carried its own hand-written flat list, unrelated to
# which modules were actually built -- so dropping a module never dropped its
# libraries. Resolving group by group means the link line follows the module
# set.

include_guard(GLOBAL)

# eve_thirdparty_libs(<out_var> <group> ...)
# Appends the link names for the given groups, in the order supplied.
function(eve_thirdparty_libs out_var)
    set(_win_debug FALSE)
    if(WIN32 AND CMAKE_BUILD_TYPE STREQUAL "Debug")
        set(_win_debug TRUE)
    endif()
    set(_emscripten FALSE)
    if(CMAKE_SYSTEM_NAME STREQUAL "Emscripten")
        set(_emscripten TRUE)
    endif()

    # The Emscripten aggregate only builds the simple vendored libraries; the
    # heavy ones are skipped. Browser audio uses Emscripten's OpenAL and
    # Web Audio decoding instead of the vendored OpenAL Soft / codec archives.
    # FreeType is an exception: the browser build enables Emscripten's port,
    # which supplies its headers and archive without a conventional link name.
    # Asking for these groups on WASM must resolve to nothing, not to a missing
    # archive.
    set(_skip_on_emscripten
        assimp medialoader_model medialoader_sound audio_codecs freetype poco poco_data poco_ssl)

    set(_libs "")
    foreach(g IN LISTS ARGN)
        if(_emscripten AND g IN_LIST _skip_on_emscripten)
            continue()
        endif()
        if(g STREQUAL "squirrel")
            if(_win_debug)
                list(APPEND _libs simplesquirrel_staticmdd sqstdlib_staticmdd squirrel_staticmdd)
            elseif(WIN32)
                list(APPEND _libs simplesquirrel_staticmd sqstdlib_staticmd squirrel_staticmd)
            else()
                list(APPEND _libs simplesquirrel_static sqstdlib_static squirrel_static)
            endif()

        elseif(g STREQUAL "sdl2")
            # Emscripten links SDL2 through -sUSE_SDL=2, set in the root CMakeLists.
            # SDL is built shared as well as static (third_party_build.cmake): the
            # dynamic route links the shared library so the whole process shares one
            # SDL state, and the archive route must stay one self-contained
            # artifact. On ELF/Mach-O the linker prefers libSDL2.so/.dylib by name
            # (SDL gives its static target the same output name), so the desktop
            # archive route selects the archive by path; Windows already gives the
            # two forms distinct names.
            #
            # Mobile keeps the name-based lookup. Android's SDL build produces
            # libSDL2.so whether or not SDL_SHARED is set, and that shared object
            # carries its own GLES dependencies; forcing the archive there asked the
            # engine link to resolve glClear/glBlendEquationOES/... itself and
            # libmain.so failed with those undefined symbols.
            if(_emscripten)
            elseif(EVENGINE_MODULE_LINKAGE STREQUAL "SHARED")
                if(_win_debug)
                    list(APPEND _libs SDL2d SDL2maind)
                elseif(WIN32)
                    list(APPEND _libs SDL2md SDL2mainmd)
                else()
                    list(APPEND _libs SDL2 SDL2main)
                endif()
            else()
                if(BUILD_PLATFORM STREQUAL "webgpu" AND _win_debug
                   AND EVENGINE_THIRD_PARTY_BINARY_DIR
                   AND EXISTS "${EVENGINE_THIRD_PARTY_BINARY_DIR}/lib/SDL2d.lib"
                   AND NOT EXISTS "${EVENGINE_THIRD_PARTY_BINARY_DIR}/lib/SDL2-staticd.lib")
                    # Older native WebGPU prefixes built static SDL only.
                    # Keep that archive usable for OBJECT; new dual-form
                    # prefixes and source builds use SDL2-staticd below.
                    list(APPEND _libs SDL2d SDL2maind)
                elseif(BUILD_PLATFORM STREQUAL "webgpu" AND WIN32 AND NOT _win_debug
                       AND EVENGINE_THIRD_PARTY_BINARY_DIR
                       AND EXISTS "${EVENGINE_THIRD_PARTY_BINARY_DIR}/lib/SDL2md.lib"
                       AND NOT EXISTS "${EVENGINE_THIRD_PARTY_BINARY_DIR}/lib/SDL2-staticmd.lib")
                    list(APPEND _libs SDL2md SDL2mainmd)
                elseif(_win_debug)
                    list(APPEND _libs SDL2-staticd SDL2maind)
                elseif(WIN32)
                    list(APPEND _libs SDL2-staticmd SDL2mainmd)
                elseif(ANDROID OR IOS OR CMAKE_SYSTEM_NAME STREQUAL "iOS")
                    list(APPEND _libs SDL2 SDL2main)
                else()
                    if(NOT DEFINED EVENGINE_TP_LIB_DIR)
                        message(FATAL_ERROR
                            "The archive route needs EVENGINE_TP_LIB_DIR to select "
                            "libSDL2.a; it is set by load_third_party()")
                    endif()
                    list(APPEND _libs "${EVENGINE_TP_LIB_DIR}/libSDL2.a" SDL2main)
                endif()
            endif()

        elseif(g STREQUAL "medialoader_image")
            if(_win_debug)
                list(APPEND _libs medialoader_imagemdd)
            elseif(WIN32)
                list(APPEND _libs medialoader_imagemd)
            else()
                list(APPEND _libs medialoader_image)
            endif()

        elseif(g STREQUAL "webp")
            list(APPEND _libs webpdemux)

        elseif(g STREQUAL "medialoader_model")
            if(_win_debug)
                list(APPEND _libs medialoader_modelmdd)
            elseif(WIN32)
                list(APPEND _libs medialoader_modelmd)
            else()
                list(APPEND _libs medialoader_model)
            endif()

        elseif(g STREQUAL "medialoader_sound")
            if(_win_debug)
                list(APPEND _libs medialoader_soundmdd)
            elseif(WIN32)
                list(APPEND _libs medialoader_soundmd)
            else()
                list(APPEND _libs medialoader_sound)
            endif()

        elseif(g STREQUAL "assimp")
            if(_win_debug)
                list(APPEND _libs assimpmdd)
            elseif(WIN32)
                list(APPEND _libs assimpmd)
            else()
                list(APPEND _libs assimp)
            endif()

        elseif(g STREQUAL "zlib")
            # Emscripten links zlib through -sUSE_ZLIB.
            if(_emscripten)
            elseif(_win_debug)
                list(APPEND _libs zlibstaticd)
            elseif(WIN32)
                list(APPEND _libs zlibstaticmd)
            else()
                list(APPEND _libs z)
            endif()

        elseif(g STREQUAL "physfs")
            if(_win_debug)
                list(APPEND _libs physfsmdd)
            elseif(WIN32)
                list(APPEND _libs physfsmd)
            else()
                list(APPEND _libs physfs)
            endif()

        elseif(g STREQUAL "lz4")
            if(_win_debug)
                list(APPEND _libs lz4mdd)
            elseif(WIN32)
                list(APPEND _libs lz4md)
            else()
                list(APPEND _libs lz4)
            endif()

        elseif(g STREQUAL "box2d")
            # The dynamic route links the shared twin (one contact registry per
            # process); the archive is the canonical target for the OBJECT /
            # release SDK route, which must stay a single self-contained
            # executable. Both exist in one install tree, so no build order can
            # change which one the route gets. See
            # third-party/Box2D/Common/b2Settings.h.
            if(EVENGINE_MODULE_LINKAGE STREQUAL "SHARED")
                list(APPEND _libs Box2D-dynamic)
            elseif(_win_debug)
                list(APPEND _libs Box2Dmdd)
            elseif(WIN32)
                list(APPEND _libs Box2Dmd)
            else()
                list(APPEND _libs Box2D)
            endif()

        elseif(g STREQUAL "jolt")
            if(EVENGINE_BUILD_JOLT)
                # Physics privately consumes Jolt's ABI/compile requirements.
                # Hosts, tests and link groups need only its archive: importing
                # Release NDEBUG there changes Vulkan-Hpp dispatcher layouts.
                # Keep LINK_ONLY in an interface for CMake 3.21 compatibility.
                if(NOT TARGET eve_jolt_link)
                    add_library(eve_jolt_link INTERFACE)
                    target_link_libraries(eve_jolt_link INTERFACE "$<LINK_ONLY:Jolt::Jolt>")
                endif()
                list(APPEND _libs eve_jolt_link)
            endif()

        elseif(g STREQUAL "box3d")
            # Same reasoning as box2d: box3d keeps its world registry in file
            # scope, so the dynamic route needs the shared twin.
            if(EVENGINE_MODULE_LINKAGE STREQUAL "SHARED")
                list(APPEND _libs box3d-dynamic)
            elseif(_win_debug)
                list(APPEND _libs box3dd)
            elseif(WIN32)
                list(APPEND _libs box3dmd)
            else()
                list(APPEND _libs box3d)
            endif()

        elseif(g STREQUAL "audio_codecs")
            if(_win_debug)
                list(APPEND _libs vorbis-staticmdd vorbisfile-staticmdd ogg-staticmdd
                                   modplug-staticmdd mpg123mdd)
            elseif(WIN32)
                list(APPEND _libs vorbis-staticmd vorbisfile-staticmd ogg-staticmd
                                   modplug-staticmd mpg123md)
            else()
                # GNU ld needs dependents first: vorbisfile -> vorbis -> ogg.
                list(APPEND _libs vorbisfile-static vorbis-static ogg-static
                                   modplug-static mpg123)
            endif()

        elseif(g STREQUAL "openal")
            if(_win_debug)
                list(APPEND _libs OpenAL32mdd)
            elseif(WIN32)
                list(APPEND _libs OpenAL32md)
            else()
                list(APPEND _libs openal)
            endif()

        elseif(g STREQUAL "freetype")
            # FreeType forces CMAKE_DEBUG_POSTFIX=d and ignores our mdd.
            if(_win_debug)
                list(APPEND _libs freetyped)
            elseif(WIN32)
                list(APPEND _libs freetypemd)
            else()
                list(APPEND _libs freetype)
            endif()

        elseif(g STREQUAL "poco_data")
            if(_win_debug)
                list(APPEND _libs PocoDataSQLitemdd PocoDatamdd)
            elseif(WIN32)
                list(APPEND _libs PocoDataSQLitemd PocoDatamd)
            else()
                list(APPEND _libs PocoDataSQLite PocoData)
            endif()

        elseif(g STREQUAL "poco_ssl")
            if(_win_debug)
                list(APPEND _libs PocoNetSSLmdd PocoCryptomdd PocoUtilmdd)
            elseif(WIN32)
                list(APPEND _libs PocoNetSSLmd PocoCryptomd PocoUtilmd)
            else()
                list(APPEND _libs PocoNetSSL PocoCrypto PocoUtil)
            endif()
            if(WIN32)
                list(APPEND _libs libssl libcrypto ws2_32 crypt32 advapi32 user32 gdi32)
            else()
                list(APPEND _libs ssl crypto ${CMAKE_DL_LIBS})
            endif()

        elseif(g STREQUAL "poco")
            if(_win_debug)
                list(APPEND _libs PocoFoundationmdd PocoNetmdd PocoJSONmdd PocoXMLmdd)
            elseif(WIN32)
                list(APPEND _libs PocoFoundationmd PocoNetmd PocoJSONmd PocoXMLmd)
            else()
                # GNU ld needs PocoNet/XML/JSON before PocoFoundation.
                list(APPEND _libs PocoNet PocoXML PocoJSON PocoFoundation)
            endif()

        elseif(g STREQUAL "xxhash")
            if(_win_debug)
                list(APPEND _libs xxHashmdd)
            elseif(WIN32)
                list(APPEND _libs xxHashmd)
            else()
                list(APPEND _libs xxHash)
            endif()

        else()
            message(FATAL_ERROR "Unknown third-party group '${g}'")
        endif()
    endforeach()

    set(${out_var} "${_libs}" PARENT_SCOPE)
endfunction()
