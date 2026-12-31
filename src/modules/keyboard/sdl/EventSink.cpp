// eve-hot-path
// Translates SDL key and text events into engine messages.
//
// This lived in the SDL event pump, which had to consult the keyboard module
// for the key-repeat setting. Owning the translation here removes that edge.

#include "common/Capability.h"
#include "keyboard/Keyboard.h"
#include "keyboard/sdl/EventSinkOwner.h"
#include "platform_event/PlatformEvent.h"
#include "platform_event/PlatformEventSink.h"
#include "platform_event/sdl/InjectedKey.h"

#include <SDL2/SDL_events.h>
#include <SDL2/SDL_keyboard.h>
#include <array>

namespace eve::keyboard::sdl {
namespace {

using eve::platform_event::Message;
using eve::platform_event::Variant;

eve::keyboard::Keyboard *g_owner = nullptr;

class KeyboardEventSink : public eve::platform_event::IPlatformEventSink {
public:
    std::array<int, SDL_NUM_SCANCODES> pending{}, frame{};

    std::array<bool, SDL_NUM_SCANCODES> injectedHeld{};

    void onPumpFinished() override {
        frame = pending;
        pending.fill(0);
    }
    void clear() {
        pending.fill(0);
        frame.fill(0);
    }

    Message *translatePlatformEvent(const void *nativeEvent) override {
        const auto &e = *static_cast<const SDL_Event *>(nativeEvent);
        switch (e.type) {
            case SDL_WINDOWEVENT:
                if (e.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
                    clear();
                    injectedHeld.fill(false);
                }
                return nullptr;
            case SDL_KEYDOWN: {
                const auto scan = e.key.keysym.scancode;
                if (!e.key.repeat && e.key.windowID == platform_event::sdl::kPlaytestKeyboardWindowId &&
                    scan > SDL_SCANCODE_UNKNOWN && scan < SDL_NUM_SCANCODES)
                    injectedHeld[scan] = true;
                if (!e.key.repeat && scan > SDL_SCANCODE_UNKNOWN && scan < SDL_NUM_SCANCODES)
                    ++pending[static_cast<size_t>(scan)];
                // Repeats are dropped unless the module opted into them.
                if (e.key.repeat) {
                    if (g_owner && !g_owner->hasKeyRepeat()) return nullptr;
                }
                const char *keyName = SDL_GetKeyName(e.key.keysym.sym);
                const char *scanName = SDL_GetScancodeName(e.key.keysym.scancode);
                return new Message("keypressed",
                                   {Variant::makeString(keyName ? keyName : ""),
                                    Variant::makeString(scanName ? scanName : ""),
                                    Variant::makeInt(e.key.repeat ? 1 : 0)});
            }
            case SDL_KEYUP: {
                const auto scan = e.key.keysym.scancode;
                if (e.key.windowID == platform_event::sdl::kPlaytestKeyboardWindowId && scan > SDL_SCANCODE_UNKNOWN &&
                    scan < SDL_NUM_SCANCODES)
                    injectedHeld[scan] = false;
                const char *keyName = SDL_GetKeyName(e.key.keysym.sym);
                const char *scanName = SDL_GetScancodeName(e.key.keysym.scancode);
                return new Message("keyreleased",
                                   {Variant::makeString(keyName ? keyName : ""),
                                    Variant::makeString(scanName ? scanName : "")});
            }
            case SDL_TEXTINPUT:
                return new Message("textinput", {Variant::makeString(e.text.text)});
            case SDL_TEXTEDITING:
                return new Message("textedited", {Variant::makeString(e.edit.text),
                                                  Variant::makeInt(e.edit.start),
                                                  Variant::makeInt(e.edit.length)});
            default:
                return nullptr;
        }
    }
};

KeyboardEventSink &keyboardSink() {
    static KeyboardEventSink sink;
    return sink;
}

struct Register {
    Register() {
        eve::cap::addListener<eve::platform_event::IPlatformEventSink>(&keyboardSink(),
                                                                       eve::platform_event::IPlatformEventSink::kInput);
    }
} g_register;

}  // namespace

void bindKeyboardEventSinkOwner(eve::keyboard::Keyboard &owner) noexcept {
    keyboardSink().clear();
    keyboardSink().injectedHeld.fill(false);
    g_owner = &owner;
}

void unbindKeyboardEventSinkOwner(eve::keyboard::Keyboard &owner) noexcept {
    if (g_owner != &owner) return;
    keyboardSink().clear();
    keyboardSink().injectedHeld.fill(false);
    g_owner = nullptr;
}

bool injectedKeyDown(int scancode) noexcept {
    return scancode > SDL_SCANCODE_UNKNOWN && scancode < SDL_NUM_SCANCODES && keyboardSink().injectedHeld[scancode];
}

}  // namespace eve::keyboard::sdl

namespace eve::keyboard {
int Keyboard::pressCount(const std::string &key) const {
    const auto scan = SDL_GetScancodeFromKey(SDL_GetKeyFromName(key.c_str()));
    return scan > SDL_SCANCODE_UNKNOWN && scan < SDL_NUM_SCANCODES ? sdl::keyboardSink().frame[scan] : 0;
}

void Keyboard::clearPressCounts() { sdl::keyboardSink().clear(); }
}  // namespace eve::keyboard
