#pragma once

#include <optional>

namespace eve::crash_reporter {

enum class Capture { Installed, Unavailable, Disabled };

/**
 * @brief Prepare crash capture before running the game, on the main thread.
 * @param argc Number of arguments.
 * @param argv Borrowed argument vector valid through the call.
 * @ownership The process owns argv. The reporter retains no references to it.
 * @lifetime Native capture handles remain open until process exit.
 * @return Capture setup status. WebAssembly delegates capture to the page.
 */
[[nodiscard]] Capture initialize(int argc, char** argv);

/**
 * @brief Dispatch the desktop helper before initializing the engine, on the main thread.
 * @param argc Number of arguments.
 * @param argv Borrowed argument vector valid through the call.
 * @ownership The process owns argv. The reporter retains no references to it.
 * @lifetime The helper owns its inherited channel until the call returns.
 * @return Helper exit code, or an empty value for normal engine invocations.
 */
[[nodiscard]] std::optional<int> runHelper(int argc, char** argv);

}  // namespace eve::crash_reporter
