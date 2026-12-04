#include <CLI11.hpp>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <iostream>
#include <rang.hpp>
#include <string>
#include <vector>
#include "CrashReporter.h"
#include "cmdline/cmdline.h"
#include "common/CrashHandler.h"
#include "common/CrashLog.h"
#include "common/SnapshotHash.h"
#include "common/config.h"

#if defined(EVENGINE_ANDROID) || defined(EVENGINE_IOS) || defined(EVENGINE_WEBGPU)
#include <SDL2/SDL.h>
#include <SDL2/SDL_main.h>
#endif

#if defined(EVENGINE_IOS)
#include "ios/ios.h"
#endif

#if defined(EVENGINE_MACOSX)
#include "macosx/macosx.h"
#endif

#if defined(EVENGINE_WEBGPU)
#include "webgpu/webplatform.h"
#endif

using namespace eve;
using namespace std;

namespace {
// Earliest code we control: runs during static initialization, before main().
const auto gEveStaticInitStart = std::chrono::steady_clock::now();
}  // namespace

class MyFormatter : public CLI::Formatter {
public:
    std::string make_usage(const CLI::App *app, std::string name) const override {
        std::string usage = "Usage: ";
        usage += name;
        usage += " [Options] [Root Folder]";
        return usage;
    }
};

int main(int argc, char **argv)
{
    if (const auto helperStatus = eve::crash_reporter::runHelper(argc, argv)) return *helperStatus;

    // Make script print() / cout diagnostics visible immediately when stdout is
    // redirected (CI logs, pipes): the C runtime fully buffers stdout when it
    // is not a console, so a startup marker from eve_init could otherwise stay
    // in the buffer and be lost when the process is killed after a smoke run.
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    std::cout.setf(std::ios::unitbuf);

    // Open the crash/error log before anything that could fail, so hard crashes
    // and uncaught exceptions are persisted (see common/CrashLog.h).
    eve::initSystemLogging();

    // Host registration point for the default snapshot content hasher. Script and tooling
    // paths cannot inject a SnapshotHashProvider, so without this they would have no digest
    // at all; a module that registered a stronger hasher first is left untouched (NoOp).
    // See common/SnapshotHash.h for why the built-in one is named non-cryptographic.
    (void)eve::registerBuiltinSnapshotHasher().status();

#if defined(EVENGINE_WINDOWS) || defined(_WIN32)
    eve::installCrashHandler();
#endif
    if (eve::crash_reporter::initialize(argc, argv) == eve::crash_reporter::Capture::Unavailable) {
        eve::recordLogEvent("warn", "Native crash reporting unavailable");
    }
#if !defined(__EMSCRIPTEN__)
    const char *testCrash = std::getenv("EVE_TEST_CRASH");
    if (testCrash && testCrash[0] != '\0' && testCrash[0] != '0') {
        std::fprintf(stderr, "[crash] EVE_TEST_CRASH: forcing a native crash\n");
#if defined(EVENGINE_WINDOWS) || defined(_WIN32)
        *static_cast<volatile int *>(nullptr) = 0;
#else
        std::raise(SIGABRT);
#endif
    }
#endif
    const auto tMain = std::chrono::steady_clock::now();
    std::fprintf(stderr, "[startup] static-init -> main(): %.1f ms\n",
                 std::chrono::duration<double, std::milli>(tMain - gEveStaticInitStart).count());
    std::fprintf(stderr, "[startup] process clock() at main(): %.1f ms\n",
                 (double) std::clock() * 1000.0 / (double) CLOCKS_PER_SEC);
#if defined(EVENGINE_IOS)
    // UIKit launches with no CLI args; inject `run <bundle game dir>` like Android Activity.
    // Qualify eve::ios to avoid ambiguity with std::ios after using-directives.
    static std::string gamePath;
    static std::vector<char *> injected;
    if (argc <= 1) {
        gamePath = eve::ios::getGameDirectory();
        if (gamePath.empty())
            gamePath = ".";
        static char runFlag[] = "run";
        injected = {argv[0], runFlag, gamePath.data()};
        argc = static_cast<int>(injected.size());
        argv = injected.data();
    }
    eve::ios::initAudioSessionInterruptionHandler();
#elif defined(EVENGINE_MACOSX)
    // Finder and direct executable launches must resolve the same bundle game,
    // independently of the caller's working directory. Bare SDK tools keep CLI behavior.
    static std::string         gamePath;
    static std::vector<char *> injected;
    if (argc <= 1) {
        gamePath = eve::macosx::getResources();
        std::error_code             ec;
        const std::filesystem::path resources(gamePath);
        if ((!gamePath.empty() && resources.extension() == ".eve" && std::filesystem::is_regular_file(resources, ec)) ||
            std::filesystem::is_regular_file(resources / "main.nut", ec)) {
            static char runFlag[] = "run";
            injected              = {argv[0], runFlag, gamePath.data()};
            argc                  = static_cast<int>(injected.size());
            argv                  = injected.data();
        }
    }
#elif defined(EVENGINE_WEBGPU)
    // The browser launches with no CLI args; inject `run <game root>` where
    // the game is the preloaded VFS mount (/game) or the CWD.
    static std::string gamePath;
    static std::vector<char *> injected;
    if (argc <= 1) {
        gamePath = eve::webgpu_platform::getGameDirectory();
        if (gamePath.empty())
            gamePath = ".";
        static char runFlag[] = "run";
        injected = {argv[0], runFlag, gamePath.data()};
        argc = static_cast<int>(injected.size());
        argv = injected.data();
    }
#endif
    const int exitCode = requireModInst(eve::cmd, Cmdline)->runArgs(argc, argv);
    // An unattended reader tells "the run finished" from "the run died" by
    // whether a session-end marker follows the session-start marker in eve.log.
    eve::recordSessionEnd(exitCode);
    return exitCode;
}
