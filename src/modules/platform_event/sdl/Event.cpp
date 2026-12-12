
#include "Event.h"

#include "common/Capability.h"
#include "common/Exception.h"
#include "common/Module.h"
#include "common/Profile.h"
#include "common/config.h"
#include "platform_event/PlatformEventSink.h"

#if __has_include(<SDL2/SDL.h>)
#include <SDL2/SDL.h>
#else
#include <SDL.h>
#endif

#include <memory>

namespace eve::platform_event::sdl {
namespace {

auto ownEventPayload(const SDL_Event &event) {
    return std::unique_ptr<char, decltype(&SDL_free)>(
        event.type == SDL_DROPFILE || event.type == SDL_DROPTEXT ? event.drop.file : nullptr, SDL_free);
}

void wakeNativeWaiter(Uint32 wakeEventType) {
    SDL_Event event{};
    event.type = wakeEventType;
    // Bypass external filters and watches for this internal marker. SDL still
    // wakes its platform waiter when SDL_ADDEVENT succeeds.
    if (SDL_PeepEvents(&event, 1, SDL_ADDEVENT, SDL_FIRSTEVENT, SDL_LASTEVENT) != 1) {
        // The engine message was already admitted. A timed wait rechecks that
        // queue even if SDL could not enqueue the marker.
        SDL_ClearError();
    }
}

}  // namespace

Event::Event() {
    if (SDL_InitSubSystem(SDL_INIT_EVENTS) < 0)
        throw eve::Exception("Could not initialize SDL events subsystem (%s)", SDL_GetError());
    wakeEventType_ = SDL_RegisterEvents(1);
    if (wakeEventType_ == static_cast<Uint32>(-1)) {
        SDL_QuitSubSystem(SDL_INIT_EVENTS);
        throw eve::Exception("Could not reserve SDL wake event (%s)", SDL_GetError());
    }
    try {
        auto published = publishMainThreadPost([type = wakeEventType_] { wakeNativeWaiter(type); });
        if (!published.ok()) throw eve::Exception("%s", published.status().describe().c_str());
    } catch (...) {
        SDL_QuitSubSystem(SDL_INIT_EVENTS);
        throw;
    }
}

Event::~Event() {
    retireMainThreadPost();
    SDL_QuitSubSystem(SDL_INIT_EVENTS);
}

void Event::pump() {
    EV_PROFILE_MODULE("event", "Event::pump");
    SDL_Event e;

    while (SDL_PollEvent(&e)) {
        const auto payload = ownEventPayload(e);
        Message *msg = convert(e);
        if (msg) push(msg);
    }

    // Per-frame work that modules hang off the pump (audio streaming, ...).
    cap::forEach<IPlatformEventSink>([](IPlatformEventSink *sink) { sink->onPumpFinished(); });
}

Message *Event::wait() {
    constexpr int queueRecheckMs = 100;
    for (;;) {
        if (Message *queued = poll()) return queued;

        SDL_Event e;
        SDL_ClearError();
        if (SDL_WaitEventTimeout(&e, queueRecheckMs) != 1) {
            if (*SDL_GetError() != '\0') return nullptr;
            continue;
        }
        if (e.type == wakeEventType_) continue;

        const auto payload = ownEventPayload(e);
        auto       message = std::unique_ptr<Message>(convert(e));
        if (message) {
            notifyPolled(*message);
            return message.release();
        }
    }
}

void Event::wakeWaiters() { wakeNativeWaiter(wakeEventType_); }

void Event::clear() {
    SDL_Event e;

    while (SDL_PollEvent(&e)) {
        const auto payload = ownEventPayload(e);
    }

    eve::platform_event::PlatformEvent::clear();
}

Message *Event::convert(const SDL_Event &e) {
    // Modules that own an event family translate it themselves; see
    // event/PlatformEventSink.h. Only window-close and quit are handled here,
    // because they are about the event loop rather than any one module.
    Message   *translated = nullptr;
    const bool consumed   = cap::forEachUntil<IPlatformEventSink>([&](IPlatformEventSink *sink) {
        if (sink->shouldConsumePlatformEvent(&e)) return true;
        translated = sink->translatePlatformEvent(&e);
        return translated != nullptr;
    });
    if (translated) return translated;
    if (consumed) return nullptr;

    switch (e.type) {
        case SDL_QUIT: return new Message("quit");
        case SDL_WINDOWEVENT:
            if (e.window.event == SDL_WINDOWEVENT_CLOSE) return new Message("quit");
            break;
        default: break;
    }
    return nullptr;
}

}  // namespace eve::platform_event::sdl
