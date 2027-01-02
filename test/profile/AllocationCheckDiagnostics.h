#pragma once

#include <cstdio>
#include <cstdlib>
#include <exception>
#include "common/CrashHandler.h"

#if defined(_MSC_VER)
#include <crtdbg.h>
#endif

namespace test_allocation {
#if defined(_WIN32)
/** @brief Report termination before the Windows runtime exits via fast fail. */
[[noreturn]] inline void reportTermination() noexcept {
    std::fputs("[allocation-check] std::terminate\n", stderr);
    std::fflush(stderr);
    try {
        SymInitialize(GetCurrentProcess(), nullptr, TRUE);
        backward::StackTrace stack;
        stack.load_here(48);
        backward::Printer printer;
        printer.snippet = false;
        printer.color_mode = backward::ColorMode::never;
        printer.print(stack, stderr);
    } catch (...) {
        std::fputs("[allocation-check] terminate backtrace unavailable\n", stderr);
    }
    std::fflush(stderr);
    std::_Exit(EXIT_FAILURE);
}
#endif
#if defined(_MSC_VER)
/** @brief Fail the probe immediately on a CRT error or assertion, without a dialog. */
inline int __cdecl reportFailure(int kind, char* message, int*) {
    if (kind != _CRT_ASSERT && kind != _CRT_ERROR) return FALSE;
    std::fputs(message, stderr);
    std::fflush(stderr);
    std::_Exit(3);
}
#endif
/** @brief Run an allocation contract with unattended exception diagnostics. */
template <typename Run>
int run(const char* name, Run body) {
#if defined(_WIN32)
    eve::installCrashHandler();
    std::set_terminate(reportTermination);
#endif
#if defined(_MSC_VER)
    _CrtSetReportMode(_CRT_WARN, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_WARN, _CRTDBG_FILE_STDERR);
    _CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ERROR, _CRTDBG_FILE_STDERR);
    _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
    _CrtSetReportHook(reportFailure);
#endif
    std::fprintf(stderr, "[allocation-check] %s: starting\n", name);
    std::fflush(stderr);
    try {
        const int result = body();
        std::fprintf(stderr, "[allocation-check] %s: exit=%d\n", name, result);
        std::fflush(stderr);
        return result;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "[allocation-check] %s: unhandled exception: %s\n", name, error.what());
    } catch (...) {
        std::fprintf(stderr, "[allocation-check] %s: unhandled non-standard exception\n", name);
    }
    std::fflush(stderr);
    return 1;
}

/** @brief Report the exact injected ordinary-allocation failure before throwing. */
inline void injecting(std::size_t index) {
    std::fprintf(stderr, "[allocation-check] injecting failure=%zu\n", index);
    std::fflush(stderr);
}
}  // namespace test_allocation
