#pragma once

#include "common/Export.h"

struct SDL_Window;

namespace eve::window::sdl {
class Window;

/**
 * @brief Bind the live Window module into the SDL event sink.
 * @ownership Borrowed; cleared when the Window module is destroyed.
 * @lifetime Valid from Window construction until Window destruction.
 */
void bindWindowEventSinkOwner(Window& owner) noexcept;
/** @brief Revoke the event watch only if it still belongs to this window module. */
void unbindWindowEventSinkOwner(Window& owner) noexcept;
/**
 * @brief Observe the active engine SDL window on the platform owner thread.
 * @return Borrowed SDL handle owned by Window, or null while no native window is open.
 * @lifetime Use synchronously before closing, recreating or changing the active window.
 * @thread Platform owner thread only.
 */
[[nodiscard]] EVENGINE_API_PLATFORM SDL_Window* activeNativeWindow() noexcept;

}  // namespace eve::window::sdl
