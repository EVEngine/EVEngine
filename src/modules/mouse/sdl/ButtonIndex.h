#pragma once
#include <SDL2/SDL_mouse.h>

namespace eve::mouse::sdl {
/** @brief Map EV button indices to SDL, used by held state and frame edges. */
constexpr int toSdlButton(int button) {
    if (button == 2) return SDL_BUTTON_RIGHT;
    if (button == 3) return SDL_BUTTON_MIDDLE;
    return button;
}
}  // namespace eve::mouse::sdl
