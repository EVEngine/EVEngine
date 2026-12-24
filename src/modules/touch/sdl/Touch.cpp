
#include "touch/sdl/Touch.h"

#include "touch/sdl/EventSinkOwner.h"

#include <SDL2/SDL_events.h>
#include <SDL2/SDL_timer.h>

#include <algorithm>

#include "common/Exception.h"

using TouchInfo = eve::touch::Touch::TouchInfo;

namespace eve::touch::sdl {

Touch::Touch() { bindTouchEventSinkOwner(*this); }

Touch::~Touch() { unbindTouchEventSinkOwner(*this); }

const std::vector<TouchInfo> &Touch::getTouches() const { return touches; }

const TouchInfo &Touch::getTouch(int64_t id) const {
    for (const auto &touch : touches) {
        if (touch.id == id) return touch;
    }

    throw Exception("Invalid active touch ID: %lld", static_cast<long long>(id));
}

void Touch::onEvent(uint32_t eventtype, const TouchInfo &info) {
    const auto phase = eventtype == SDL_FINGERDOWN ? ContactPhase::Down
                       : eventtype == SDL_FINGERUP ? ContactPhase::Up
                                                   : ContactPhase::Move;
    if (eventtype == SDL_FINGERDOWN || eventtype == SDL_FINGERUP || eventtype == SDL_FINGERMOTION) {
        const auto status = submitContact(
            {phase,
             info.id,
             {info.x, info.y},
             static_cast<double>(SDL_GetPerformanceCounter()) / static_cast<double>(SDL_GetPerformanceFrequency())});
        // SDL can send unmatched motion/up after focus recovery; raw contact cache remains authoritative.
        if (status != TouchAdmission::Accepted && status != TouchAdmission::UnknownContact) cancelGestures();
    }
    auto compare = [&](const TouchInfo &touch) -> bool { return touch.id == info.id; };

    switch (eventtype) {
        case SDL_FINGERDOWN:
            touches.erase(std::remove_if(touches.begin(), touches.end(), compare), touches.end());
            touches.push_back(info);
            break;
        case SDL_FINGERMOTION: {
            for (TouchInfo &touch : touches) {
                if (touch.id == info.id) touch = info;
            }
            break;
        }
        case SDL_FINGERUP: touches.erase(std::remove_if(touches.begin(), touches.end(), compare), touches.end()); break;
        default: break;
    }
}

}  // namespace eve::touch::sdl
