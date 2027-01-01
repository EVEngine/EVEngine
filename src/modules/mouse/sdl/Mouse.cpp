#include "mouse/sdl/Mouse.h"
#include "common/Exception.h"
#include "mouse/sdl/ButtonIndex.h"
#include "mouse/sdl/InjectedPointer.h"
#include "window/Window.h"
#include "window/sdl/EventSinkOwner.h"
#include "window/sdl/Window.h"

#include <SDL2/SDL.h>
#include <SDL2/SDL_mouse.h>
#include <cmath>
#include <limits>
#include <utility>
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace eve::mouse::sdl {

Mouse::Mouse()
	: curCursor(nullptr)
{
	// SDL may need the video subsystem in order to clean up the cursor when
	// quitting. Subsystems are reference-counted.
        if (SDL_InitSubSystem(SDL_INIT_VIDEO) < 0)
            throw Exception("Could not initialize SDL video subsystem (%s)", SDL_GetError());
}

Mouse::~Mouse()
{
	if (curCursor)
		setCursor();

        systemCursors.clear();

        SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

eve::mouse::Cursor *Mouse::newCursor(eve::image::ImageData *data, int hotx, int hoty)
{
	return new Cursor(data, hotx, hoty);
}

eve::mouse::Cursor *Mouse::getSystemCursor(std::string cursortype) {
    const auto found = systemCursors.find(cursortype);
    if (found != systemCursors.end()) return found->second.get();
    auto cursor = std::make_unique<Cursor>(cursortype);
    return systemCursors.emplace(std::move(cursortype), std::move(cursor)).first->second.get();
}

void Mouse::setCursor(eve::mouse::Cursor *cursor) {
    if (!cursor) {
        setCursor();
        return;
    }
    SDL_SetCursor(static_cast<SDL_Cursor *>(cursor->getHandle()));
    curCursor = cursor;
}

void Mouse::setCursor()
{
	curCursor = nullptr;
	SDL_SetCursor(SDL_GetDefaultCursor());
}

eve::mouse::Cursor *Mouse::getCursor() const
{
	return curCursor;
}


bool Mouse::isCursorSupported() const
{
	return SDL_GetDefaultCursor() != nullptr;
}

double Mouse::getX() const {
    double x, y;
    getPosition(x, y);
    return x;
}

double Mouse::getY() const {
    double x, y;
    getPosition(x, y);
    return y;
}

void Mouse::getPosition(double &x, double &y) const {
    if (const auto position = injectedPosition()) {
        x = position->x;
        y = position->y;
        return;
    }
    int mx, my;
    SDL_GetMouseState(&mx, &my);
#if defined(_WIN32)
    // A warp can move the OS cursor without delivering WM_MOUSEMOVE. With no
    // mouse focus SDL retains its old event coordinates; query the OS relative
    // to the keyboard-focused window instead. Relative mode stays event-based.
    if (!SDL_GetMouseFocus() && !SDL_GetRelativeMouseMode()) {
        if (auto *focusedWindow = SDL_GetKeyboardFocus()) {
            POINT cursor;
            // SDL_GetGlobalMouseState has no query-failure status. A service
            // desktop can deny GetCursorPos; preserve SDL's cache in that case.
            if (GetCursorPos(&cursor)) {
                int windowX, windowY;
                SDL_GetWindowPosition(focusedWindow, &windowX, &windowY);
                x = double(cursor.x) - windowX;
                y = double(cursor.y) - windowY;
                return;
            }
        }
    }
#endif

    x = (double)mx;
    y = (double)my;
}

void Mouse::setPosition(double x, double y) {
    const auto valid = [](double coordinate) {
        return std::isfinite(coordinate) && coordinate >= (std::numeric_limits<int>::min)() &&
               coordinate <= (std::numeric_limits<int>::max)();
    };
    if (!valid(x) || !valid(y))
        throw Exception("Mouse position must be finite and within the SDL integer coordinate range");
    if (auto *handle = window::sdl::activeNativeWindow()) {
        forgetInjectedPosition();
        SDL_WarpMouseInWindow(handle, static_cast<int>(x), static_cast<int>(y));
        // SDL_WarpMouse doesn't directly update SDL's internal mouse state on
        // Linux/Windows; pump so the next getPosition sees the new coordinates.
        SDL_PumpEvents();
    }
}

void Mouse::setX(double x)
{
	setPosition(x, getY());
}

void Mouse::setY(double y)
{
	setPosition(getX(), y);
}

void Mouse::setVisible(bool visible)
{
	SDL_ShowCursor(visible ? SDL_ENABLE : SDL_DISABLE);
}

bool Mouse::isDown(const std::vector<int> &buttons) const {
    Uint32 buttonstate = SDL_GetMouseState(nullptr, nullptr) | injectedButtons();

    for (int button : buttons) {
        button = toSdlButton(button);
        if (button <= 0 || button > 32) continue;
        if (buttonstate & (Uint32{1} << (button - 1))) return true;
    }

    return false;
}

bool Mouse::isVisible() const
{
	return SDL_ShowCursor(SDL_QUERY) == SDL_ENABLE;
}

void Mouse::setGrabbed(bool grab) {
    if (auto *handle = window::sdl::activeNativeWindow()) {
#if SDL_VERSION_ATLEAST(2, 0, 16)
        SDL_SetWindowMouseGrab(handle, grab ? SDL_TRUE : SDL_FALSE);
#else
        SDL_SetWindowGrab(handle, grab ? SDL_TRUE : SDL_FALSE);
#endif
    }
}

bool Mouse::isGrabbed() const {
    auto *handle = window::sdl::activeNativeWindow();
    if (!handle) return false;
#if SDL_VERSION_ATLEAST(2, 0, 16)
    return SDL_GetWindowMouseGrab(handle) == SDL_TRUE;
#else
    return SDL_GetWindowGrab(handle) == SDL_TRUE;
#endif
}

Result<void> Mouse::setRelativeMode(bool relative) {
    if (SDL_SetRelativeMouseMode(relative ? SDL_TRUE : SDL_FALSE) < 0)
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::Failed, SDL_GetError(), "mouse.relative-mode"));
    return Result<void>::success();
}

bool Mouse::getRelativeMode() const
{
	return SDL_GetRelativeMouseMode() != SDL_FALSE;
}

double Mouse::getMovementX()
{
	int x = 0, y = 0;
	SDL_GetRelativeMouseState(&x, &y);
        double relativeX = x;
        lastRelY = y;
        consumeInjectedMotion(relativeX, lastRelY);
        return relativeX;
}

double Mouse::getMovementY() const
{
	return double(lastRelY);
}

} // eve::mouse::sdl
