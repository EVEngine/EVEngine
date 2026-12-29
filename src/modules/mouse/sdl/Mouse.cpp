#include "mouse/sdl/Mouse.h"
#include "mouse/sdl/ButtonIndex.h"
#include "mouse/sdl/InjectedPointer.h"
#include "window/Window.h"
#include "window/sdl/Window.h"

#include <SDL2/SDL_mouse.h>
#if defined(_WIN32)
#include <windows.h>
#endif

namespace eve::mouse::sdl {

// SDL reports mouse coordinates in the window coordinate system in OS X, but
// we want them in pixel coordinates (may be different with high-DPI enabled.)
static void windowToDPICoords(double *x, double *y)
{
	// if (window)
	// 	window->windowToDPICoords(x, y);
}

// And vice versa for setting mouse coordinates.
static void DPIToWindowCoords(double *x, double *y)
{
	// if (window)
		// window->DPIToWindowCoords(x, y);
}


Mouse::Mouse()
	: curCursor(nullptr)
{
	// SDL may need the video subsystem in order to clean up the cursor when
	// quitting. Subsystems are reference-counted.
	SDL_InitSubSystem(SDL_INIT_VIDEO);
}

Mouse::~Mouse()
{
	if (curCursor)
		setCursor();

	for (auto &c : systemCursors)
		delete c.second;

	SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

eve::mouse::Cursor *Mouse::newCursor(eve::image::ImageData *data, int hotx, int hoty)
{
	return new Cursor(data, hotx, hoty);
}

eve::mouse::Cursor *Mouse::getSystemCursor(std::string cursortype)
{
	Cursor *cursor = nullptr;
	auto it = systemCursors.find(cursortype);

	if (it != systemCursors.end())
		cursor = it->second;
	else
	{
		cursor = new Cursor(cursortype);
		systemCursors[cursortype] = cursor;
	}

	return cursor;
}

void Mouse::setCursor(eve::mouse::Cursor *cursor)
{
	curCursor = cursor;
	SDL_SetCursor((SDL_Cursor *) cursor->getHandle());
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
        windowToDPICoords(&x, &y);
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
                mx = cursor.x - windowX;
                my = cursor.y - windowY;
            }
        }
    }
#endif

    x = (double)mx;
    y = (double)my;
    windowToDPICoords(&x, &y);
}

void Mouse::setPosition(double x, double y)
{
	// Avoid `auto window = getModInst(window, ...)` — local name shadows namespace `window`.
	auto *winMod = eve::ModuleManager::getInstance<eve::window::Window>("Window");

	SDL_Window *handle = nullptr;
	if (winMod)
		handle = (SDL_Window *) winMod->getHandle();

	DPIToWindowCoords(&x, &y);
	if (handle) {
            forgetInjectedPosition();
            SDL_WarpMouseInWindow(handle, (int)x, (int)y);
            // SDL_WarpMouse doesn't directly update SDL's internal mouse state on
            // Linux/Windows; pump so the next getPosition sees the new coords.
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

void Mouse::setGrabbed(bool grab)
{
	// if (window)
	// 	window->setMouseGrab(grab);
}

bool Mouse::isGrabbed() const
{
	// if (window)
	// 	return window->isMouseGrabbed();
	// else
		return false;
}

bool Mouse::setRelativeMode(bool relative)
{
	return SDL_SetRelativeMouseMode(relative ? SDL_TRUE : SDL_FALSE) == 0;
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
