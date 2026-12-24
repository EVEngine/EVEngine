// eve-hot-path
// Keeps the window settings and the render surface aligned with the platform.
//
// Two things used to live in the SDL event pump and forced it to depend on both
// window and graphics: resize handling, and the app background/foreground
// callback that tears down and rebuilds the Vulkan surface on mobile. Desktop
// minimize / restore is handled here too so present skips a zero-extent
// swapchain while the window stays iconified.

#include "common/Capability.h"
#include "common/WindowSurfaceHost.h"
#include "platform_event/PlatformEventSink.h"
#include "window/sdl/EventSinkOwner.h"
#include "window/sdl/Window.h"

#include <SDL2/SDL.h>

#include <algorithm>
#include <limits>

namespace eve::window::sdl {
namespace {

Window *g_owner        = nullptr;
bool    watchInstalled = false;

bool belongsToWindow(Uint32 id) {
    auto *native = activeNativeWindow();
    return native && SDL_GetWindowID(native) == id;
}

/** Re-reads the real window size after a resize, rotation or resume. */
void syncWindowPixelSize() {
    auto *native = activeNativeWindow();
    if (!native) return;

    int lw = 0, lh = 0;
    SDL_GetWindowSize(native, &lw, &lh);
    constexpr int  maximum = (std::numeric_limits<uint16_t>::max)();
    WindowSettings s       = g_owner->getWindowSettings();
    s.width                = static_cast<uint16_t>(std::clamp(lw, 1, maximum));
    s.height               = static_cast<uint16_t>(std::clamp(lh, 1, maximum));
    // Keep settings + graphics viewport aligned after rotation / resume.
    g_owner->updateSettings(s, true);
}

/** Pause presenting while minimized/hidden; resume when shown again. */
void pausePresenting(IWindowSurfaceHost *surfaceHost) {
    if (surfaceHost) surfaceHost->setActive(false);
}

/** Resume presenting after restore/foreground; optionally rebuild the surface. */
void resumePresenting(IWindowSurfaceHost *surfaceHost, bool recreateSurface) {
    if (!surfaceHost) return;
    // SHOWN can race with MINIMIZED on some WMs; stay paused while iconified.
    if (g_owner && g_owner->isMinimized()) return;
    if (recreateSurface) surfaceHost->requestSurfaceRecreate();
    surfaceHost->setActive(true);
    syncWindowPixelSize();
}

/**
 * SDL event watches fire the moment the event is posted inside SDL, unlike
 * SDL_PollEvent. The mobile background/foreground transitions have to be
 * handled there: by the time the poll loop runs, the native surface is already
 * gone. Desktop minimize/restore uses the same watch so present stops before
 * the next frame touches a zero-extent swapchain.
 */
int SDLCALL watchAppEvents(void * /*udata*/, SDL_Event *event) {
    if (!activeNativeWindow()) return 1;
    auto *surfaceHost = eve::cap::query<IWindowSurfaceHost>();
    if (!surfaceHost) return 1;

    switch (event->type) {
        case SDL_APP_DIDENTERBACKGROUND:
            // Stop presenting: the native surface is being torn down.
            pausePresenting(surfaceHost);
            break;
        case SDL_APP_WILLENTERFOREGROUND:
        case SDL_APP_DIDENTERFOREGROUND:
            // The native window is recreated on resume; rebuild the render
            // surface and swapchain, then resume presenting.
            resumePresenting(surfaceHost, /*recreateSurface=*/true);
            break;
        case SDL_WINDOWEVENT:
            if (!belongsToWindow(event->window.windowID)) break;
            switch (event->window.event) {
                case SDL_WINDOWEVENT_MINIMIZED:
                case SDL_WINDOWEVENT_HIDDEN:
                    // Desktop minimize / hide: surface usually stays alive, but
                    // drawable extent may become 0 — pause presenting.
                    pausePresenting(surfaceHost);
                    break;
                case SDL_WINDOWEVENT_RESTORED:
                case SDL_WINDOWEVENT_SHOWN:
                    // Desktop restore: mark swapchain dirty via setActive(true).
                    // Do not tear down the VkSurfaceKHR (unlike mobile resume).
                    resumePresenting(surfaceHost, /*recreateSurface=*/false);
                    break;
                default: break;
            }
            break;
        default:
            break;
    }
    return 1;
}

class WindowEventSink : public eve::platform_event::IPlatformEventSink {
public:
    bool shouldConsumePlatformEvent(const void *nativeEvent) override {
        const auto &e = *static_cast<const SDL_Event *>(nativeEvent);
        if (e.type == SDL_WINDOWEVENT &&
            (e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED || e.window.event == SDL_WINDOWEVENT_RESIZED) &&
            belongsToWindow(e.window.windowID))
            syncWindowPixelSize();
        // Never consume: SDL_WINDOWEVENT_CLOSE still has to reach the pump,
        // which turns it into "quit".
        return false;
    }

    void onPumpFinished() override {
        // Deferred to the first pump because the watch can only be added once
        // SDL is initialized, which is later than static registration.
        if (!g_owner || watchInstalled) return;
        watchInstalled = true;
        SDL_AddEventWatch(watchAppEvents, nullptr);
    }
};

struct Register {
    Register() {
        static WindowEventSink sink;
        eve::cap::addListener<eve::platform_event::IPlatformEventSink>(
            &sink, eve::platform_event::IPlatformEventSink::kSurface);
    }
} g_register;

}  // namespace

SDL_Window *activeNativeWindow() noexcept {
    return g_owner ? static_cast<SDL_Window *>(g_owner->getHandle()) : nullptr;
}

void bindWindowEventSinkOwner(Window &owner) noexcept { g_owner = &owner; }

void unbindWindowEventSinkOwner(Window &owner) noexcept {
    if (g_owner != &owner) return;
    if (watchInstalled) SDL_DelEventWatch(watchAppEvents, nullptr);
    watchInstalled = false;
    g_owner        = nullptr;
}

}  // namespace eve::window::sdl
