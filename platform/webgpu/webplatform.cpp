#include "webgpu/webplatform.h"

#include <cstdlib>
#include <string>

#if defined(__EMSCRIPTEN__)
#include <emscripten/emscripten.h>
#else
#include <filesystem>
#endif

namespace eve {
namespace webgpu_platform {

namespace {
const char *envOr(const char *name, const char *fallback) {
    const char *v = std::getenv(name);
    return (v && *v) ? v : fallback;
}
}  // namespace

std::string getGameDirectory() {
#if defined(__EMSCRIPTEN__)
    return "/game";
#else
    return envOr("EVENGINE_WEBGPU_GAME_DIR", ".");
#endif
}

std::string getAppdataDirectory() {
#if defined(__EMSCRIPTEN__)
    return "/persist";
#else
    const char *base = envOr("EVENGINE_WEBGPU_APPDATA", "appdata");
    return std::filesystem::absolute(base).generic_string();
#endif
}

std::string getHomeDirectory() {
#if defined(__EMSCRIPTEN__)
    return "/";
#else
    return std::filesystem::current_path().generic_string();
#endif
}

std::string getExecutablePath() {
#if defined(__EMSCRIPTEN__)
    return std::string("eve.html");
#else
    return std::string("eve");
#endif
}

bool openURL(const std::string &url) {
#if defined(__EMSCRIPTEN__)
    // Pass text as data, never interpolate it into executable JavaScript.
    // clang-format off
    return MAIN_THREAD_EM_ASM_INT({ return window.open(UTF8ToString($0), '_blank') !== null; }, url.c_str()) != 0;
    // clang-format on
#else
    (void)url;
    return false;
#endif
}

void vibrate() {
#if defined(__EMSCRIPTEN__)
    emscripten_run_script("if (navigator.vibrate) navigator.vibrate(500);");
#endif
}

bool hasBackgroundMusic() { return false; }

void pumpEvents() {
#if defined(__EMSCRIPTEN__)
    // Non-blocking browser event / callback drain. Works both on the main
    // thread and inside pthread workers (emscripten_sleep below is a busy
    // return to the browser, not a real sleep).
    emscripten_sleep(0);
#endif
}

}  // namespace webgpu_platform
}  // namespace eve
