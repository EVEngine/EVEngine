#pragma once
#include "common/MouseButtonId.h"

namespace eve::mouse::sdl {
/** @brief Map EV button indices to SDL, used by held state and frame edges. */
constexpr int toSdlButton(int button) {
    for (const auto& id : input::mouseButtons)
        if (id.script == button) return id.injection;
    return button;
}
}  // namespace eve::mouse::sdl
