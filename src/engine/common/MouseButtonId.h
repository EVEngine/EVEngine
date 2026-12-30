#pragma once

#include <array>
#include <string_view>

namespace eve::input {
/** @brief Stable mouse name and its legacy script and input-injection indices. */
struct MouseButtonId {
    std::string_view name;
    int              script;
    int              injection;
};

inline constexpr std::array<MouseButtonId, 5> mouseButtons{{
    {"left", 1, 1},
    {"right", 2, 3},
    {"middle", 3, 2},
    {"x1", 4, 4},
    {"x2", 5, 5},
}};

/**
 * @brief Resolve a case-sensitive button name on any thread.
 * @param name Lowercase mouse button name.
 * @return Matching descriptor, or nullptr for an unknown name.
 * @ownership Borrowed from the immutable button table.
 * @lifetime Valid for the lifetime of the program.
 */
[[nodiscard]] constexpr const MouseButtonId* findMouseButton(std::string_view name) noexcept {
    for (const auto& button : mouseButtons)
        if (button.name == name) return &button;
    return nullptr;
}
}  // namespace eve::input
