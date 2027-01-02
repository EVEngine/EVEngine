#include <SDL2/SDL_events.h>
#include <SDL2/SDL_version.h>
#include <array>
#include <cmath>
#include "mouse/Mouse.h"
#include "mouse/sdl/ButtonIndex.h"
#include "mouse/sdl/InjectedPointer.h"
#include "platform_event/PlatformEventSink.h"
#include "platform_event/sdl/InjectedKey.h"

namespace eve::mouse::sdl {
namespace {
// The linked backend owns one event-thread frame snapshot. Reading it never
// consumes input, so two independent camera/UI readers see the same frame.
class WheelSink final : public platform_event::IPlatformEventSink {
public:
    platform_event::Message* translatePlatformEvent(const void* nativeEvent) override {
        const auto& event = *static_cast<const SDL_Event*>(nativeEvent);
        if (event.type == SDL_MOUSEMOTION) {
            hasPosition = event.motion.windowID == platform_event::sdl::kPlaytestPointerWindowId;
            if (hasPosition) {
                x = event.motion.x;
                y = event.motion.y;
                dx += event.motion.xrel;
                dy += event.motion.yrel;
            }
        }
        if (event.type == SDL_MOUSEBUTTONDOWN || event.type == SDL_MOUSEBUTTONUP) {
            hasPosition = event.button.windowID == platform_event::sdl::kPlaytestPointerWindowId;
            if (hasPosition) {
                x = event.button.x;
                y = event.button.y;
                if (event.button.button > 0 && event.button.button <= 32) {
                    const auto mask = Uint32{1} << (event.button.button - 1);
                    if (event.type == SDL_MOUSEBUTTONDOWN)
                        held |= mask;
                    else
                        held &= ~mask;
                }
            }
        }
        if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button < pendingButtons.size())
            ++pendingButtons[event.button.button];
        if (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_FOCUS_LOST) clearButtons();
        if (event.type != SDL_MOUSEWHEEL) return nullptr;
#if SDL_VERSION_ATLEAST(2, 0, 18)
        const float x = event.wheel.preciseX, y = event.wheel.preciseY;
#else
        const float x = static_cast<float>(event.wheel.x), y = static_cast<float>(event.wheel.y);
#endif
        const float direction = event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1.f : 1.f;
        if (std::isfinite(x) && std::isfinite(y)) {
            pendingX += x * direction;
            pendingY += y * direction;
        }
        return nullptr;  // Other listeners may still inspect the event.
    }
    void onPumpFinished() override {
        buttons = pendingButtons;
        pendingButtons.fill(0);
        frameX   = pendingX;
        frameY   = pendingY;
        pendingX = pendingY = 0.f;
    }
    void clearButtons() {
        pendingButtons.fill(0);
        buttons.fill(0);
        hasPosition = false;
        held        = 0;
        dx = dy = 0;
    }
    std::array<int, 33> buttons{};
    bool                hasPosition = false;
    int                 x = 0, y = 0;
    double              dx = 0, dy = 0;
    Uint32              held   = 0;
    float frameX = 0.f, frameY = 0.f;

private:
    std::array<int, 33> pendingButtons{};
    float pendingX = 0.f, pendingY = 0.f;
};
WheelSink& wheelSink() {
    static WheelSink sink;
    return sink;
}
struct Register {
    Register() {
        cap::addListener<platform_event::IPlatformEventSink>(&wheelSink(), platform_event::IPlatformEventSink::kInput);
    }
} registration;
}  // namespace
std::optional<PointerPosition> injectedPosition() {
    const auto& sink = wheelSink();
    if (!sink.hasPosition) return std::nullopt;
    return PointerPosition{sink.x, sink.y};
}
std::uint32_t injectedButtons() { return wheelSink().held; }
void          consumeInjectedMotion(double& x, double& y) {
    auto& sink = wheelSink();
    x += sink.dx;
    y += sink.dy;
    sink.dx = sink.dy = 0;
}
void forgetInjectedPosition() { wheelSink().hasPosition = false; }
}  // namespace eve::mouse::sdl

namespace eve::mouse {
int Mouse::pressCount(int button) const {
    const auto  index  = sdl::toSdlButton(button);
    const auto& counts = sdl::wheelSink().buttons;
    return index > 0 && static_cast<size_t>(index) < counts.size() ? counts[index] : 0;
}

void Mouse::clearPressCounts() { sdl::wheelSink().clearButtons(); }

float Mouse::getWheelX() const { return sdl::wheelSink().frameX; }
float Mouse::getWheelY() const { return sdl::wheelSink().frameY; }
}  // namespace eve::mouse
