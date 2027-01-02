#include "keyboard/sdl/Keyboard.h"

#include "common/Exception.h"
#include "keyboard/sdl/EventSinkOwner.h"
#include "window/Window.h"

#include <SDL2/SDL.h>
#include <SDL2/SDL_keyboard.h>

#include <cmath>
#include <limits>
#include <span>

namespace eve::keyboard::sdl {
namespace {

template <class ResolveScancode>
bool anyDown(std::span<const std::string> names, ResolveScancode resolve) {
    const Uint8* state = SDL_GetKeyboardState(nullptr);
    if (!state) return false;
    for (const auto& name : names) {
        const SDL_Scancode scancode = resolve(name.c_str());
        if (scancode != SDL_SCANCODE_UNKNOWN && (state[scancode] || injectedKeyDown(scancode))) return true;
    }
    return false;
}

SDL_Scancode namedKeyScancode(const char* name) { return SDL_GetScancodeFromKey(SDL_GetKeyFromName(name)); }

}  // namespace

Keyboard::Keyboard() {
    // Video subsystem owns the keyboard state / text input on most backends.
    if (SDL_InitSubSystem(SDL_INIT_VIDEO) < 0)
        throw Exception("Could not initialize SDL video subsystem (%s)", SDL_GetError());
    bindKeyboardEventSinkOwner(*this);
}

Keyboard::~Keyboard() {
    unbindKeyboardEventSinkOwner(*this);
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

void Keyboard::setKeyRepeat(bool enable) {
    keyRepeat_ = enable;
}

bool Keyboard::hasKeyRepeat() const {
    return keyRepeat_;
}

bool Keyboard::isDown(const std::string& key) const {
    return anyDown(std::span<const std::string>(&key, 1), namedKeyScancode);
}

bool Keyboard::isDown(const std::vector<std::string>& keys) const { return anyDown(keys, namedKeyScancode); }

bool Keyboard::isScancodeDown(const std::string& scancode) const {
    return anyDown(std::span<const std::string>(&scancode, 1), SDL_GetScancodeFromName);
}

bool Keyboard::isScancodeDown(const std::vector<std::string>& scancodes) const {
    return anyDown(scancodes, SDL_GetScancodeFromName);
}

std::string Keyboard::getKeyFromScancode(const std::string& scancode) const {
    SDL_Scancode sdlScancode = SDL_GetScancodeFromName(scancode.c_str());
    if (sdlScancode == SDL_SCANCODE_UNKNOWN) return {};
    SDL_Keycode key = SDL_GetKeyFromScancode(sdlScancode);
    if (key == SDLK_UNKNOWN) return {};
    const char* keyName = SDL_GetKeyName(key);
    return keyName ? keyName : std::string{};
}

std::string Keyboard::getScancodeFromKey(const std::string& key) const {
    SDL_Keycode sdlKey = SDL_GetKeyFromName(key.c_str());
    if (sdlKey == SDLK_UNKNOWN) return {};
    SDL_Scancode scancode = SDL_GetScancodeFromKey(sdlKey);
    if (scancode == SDL_SCANCODE_UNKNOWN) return {};
    const char* scancodeName = SDL_GetScancodeName(scancode);
    return scancodeName ? scancodeName : std::string{};
}

void Keyboard::setTextInput(bool enable) {
    if (enable)
        SDL_StartTextInput();
    else
        SDL_StopTextInput();
}

void Keyboard::setTextInput(bool enable, double x, double y, double w, double h) {
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(w) || !std::isfinite(h) || w < 0 || h < 0)
        throw Exception("Keyboard.setTextInput: rectangle must be finite with non-negative width and height.");
    // SDL_SetTextInputRect expects window coords; API takes pixels.
    auto* window = getModInst(window, Window);
    if (window) {
        window->DPIToWindowCoords(&x, &y);
        window->DPIToWindowCoords(&w, &h);
    }

    const auto coordinate = [](double value) {
        const double integral = std::trunc(value);
        if (!std::isfinite(integral) || integral < std::numeric_limits<int>::min() ||
            integral > std::numeric_limits<int>::max())
            throw Exception("Keyboard.setTextInput: converted rectangle exceeds the SDL integer coordinate range.");
        return static_cast<int>(integral);
    };
    if (w < 0 || h < 0) throw Exception("Keyboard.setTextInput: converted rectangle has negative width or height.");
    SDL_Rect rect = {coordinate(x), coordinate(y), coordinate(w), coordinate(h)};
    SDL_SetTextInputRect(&rect);
    setTextInput(enable);
}

bool Keyboard::hasTextInput() const {
    return SDL_IsTextInputActive() != SDL_FALSE;
}

bool Keyboard::hasScreenKeyboard() const {
    return SDL_HasScreenKeyboardSupport() != SDL_FALSE;
}

}  // namespace eve::keyboard::sdl
