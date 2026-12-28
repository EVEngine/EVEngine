#pragma once
#include <cstdint>
#include <optional>

namespace eve::mouse::sdl {
// Event-thread state for queued pointer events that SDL does not add to its device cache.
struct PointerPosition {
    int x, y;
};
[[nodiscard]] std::optional<PointerPosition> injectedPosition();
std::uint32_t injectedButtons();
void consumeInjectedMotion(double& x, double& y);
void forgetInjectedPosition();
}
