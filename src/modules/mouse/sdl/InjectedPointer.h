#pragma once
#include <cstdint>

namespace eve::mouse::sdl {
// Event-thread state for queued pointer events that SDL does not add to its device cache.
bool injectedPosition(double& x, double& y);
std::uint32_t injectedButtons();
void consumeInjectedMotion(double& x, double& y);
void forgetInjectedPosition();
}
