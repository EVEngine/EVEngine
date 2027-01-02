# Native codec libraries are a module-level opt-in, not a runtime fallback.
set(EVENGINE_MODULE_VIDEO OFF CACHE BOOL "Enable native FFmpeg video and audio playback")
# L2 -- video/audio transport; presentation uses the existing image/graphics API.
eve_declare_module(NAME video LAYER 2 SCRIPT Video SLOT video
                   DEPS filesystem image
                   THIRDPARTY sdl2)
