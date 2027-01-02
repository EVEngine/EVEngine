#pragma once

#include <cstdint>

namespace eve::platform_event::sdl {
// Virtual window identity used only by events from the playtest injector.
// SDL_PushEvent does not update the SDL hardware keyboard state.
inline constexpr std::uint32_t kPlaytestKeyboardWindowId = UINT32_MAX;
inline constexpr std::uint32_t kPlaytestPointerWindowId  = UINT32_MAX;
}
