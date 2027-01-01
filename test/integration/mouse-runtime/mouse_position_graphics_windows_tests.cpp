// clang-format off
/* eve-test-policy:
{"schema":"evengine.test-policy","version":1,"default":"render-window","module":"mouse","modules":["mouse","window"]}
*/
// clang-format on

// Keep this window integration case in the graphics executable: its Windows-only
// registration must not create an otherwise empty platform executable on Linux.
#include "common/Exception.h"
#include "mouse/Mouse.h"
#include "window/Window.h"
#include "zeroerr/unittest.h"

#if defined(_WIN32)
#include <SDL2/SDL.h>
#include <SDL2/SDL_syswm.h>
#include <limits>
#include <memory>
#include "image/ImageData.h"

namespace {
// Model a desktop session that accepts warps but delivers no mouse motion.
LRESULT CALLBACK suppressMouseMotion(int code, WPARAM removed, LPARAM message) {
    if (code >= 0 && removed == PM_REMOVE) {
        auto* event = reinterpret_cast<MSG*>(message);
        if (event->message == WM_MOUSEMOVE) event->message = WM_NULL;
    }
    return CallNextHookEx(nullptr, code, removed, message);
}

struct DesktopState {
    POINT                cursor{};
    bool                 cursorKnown = false;
    HHOOK                hook        = nullptr;
    eve::window::Window* window      = nullptr;
    DesktopState() { cursorKnown = GetCursorPos(&cursor) != 0; }
    ~DesktopState() {
        if (hook) UnhookWindowsHookEx(hook);
        if (window) window->close();
        if (cursorKnown) SetCursorPos(cursor.x, cursor.y);
    }
};
}  // namespace

TEST_CASE("mouse.positionWithoutMotionDelivery") {
    DesktopState desktop;
    desktop.window = eve::window::Window::create();
    REQUIRE(desktop.window != nullptr);
    eve::window::WindowSettings settings;
    settings.width    = 320;
    settings.height   = 240;
    settings.centered = true;
    REQUIRE(desktop.window->setWindowSettings(settings));
    auto* window = static_cast<SDL_Window*>(desktop.window->getHandle());
    REQUIRE(window != nullptr);
    auto* mouse = eve::mouse::Mouse::create();
    REQUIRE(mouse != nullptr);
    SDL_RaiseWindow(window);
    SDL_PumpEvents();
    mouse->setPosition(50, 60);
    SDL_SysWMinfo wmInfo{};
    SDL_VERSION(&wmInfo.version);
    REQUIRE(SDL_GetWindowWMInfo(window, &wmInfo) == SDL_TRUE);
    // Seed the ordinary SDL cache, then remove mouse focus without keyboard focus.
    SendMessageW(wmInfo.info.win.window, WM_MOUSEMOVE, 0, MAKELPARAM(50, 60));
    desktop.hook = SetWindowsHookExW(WH_GETMESSAGE, suppressMouseMotion, nullptr, GetCurrentThreadId());
    REQUIRE(desktop.hook != nullptr);
    SendMessageW(wmInfo.info.win.window, WM_MOUSELEAVE, 0, 0);
    mouse->setPosition(80, 60);
    REQUIRE(SDL_GetMouseFocus() == nullptr);
    REQUIRE(SDL_GetKeyboardFocus() == window);
    int cachedX, cachedY;
    SDL_GetMouseState(&cachedX, &cachedY);
    REQUIRE(cachedX != 80);
    POINT  osCursor{};
    double x, y;
    if (GetCursorPos(&osCursor)) {
        mouse->getPosition(x, y);
        CHECK(x == 80);
        CHECK(y == 60);
        CHECK(mouse->getX() == 80);
        CHECK(mouse->getY() == 60);
        mouse->setY(90);
        mouse->getPosition(x, y);
        CHECK(x == 80);
        CHECK(y == 90);
        mouse->setX(100);
        mouse->getPosition(x, y);
        CHECK(x == 100);
        CHECK(y == 90);
    } else {
        // A service desktop may deny OS cursor access. Preserve real SDL state,
        // rather than turning an unavailable global position into (-windowX,...).
        mouse->getPosition(x, y);
        CHECK(x == cachedX);
        CHECK(y == cachedY);
        CHECK(mouse->getX() == cachedX);
        CHECK(mouse->getY() == cachedY);
        mouse->setY(90);
        mouse->getPosition(x, y);
        CHECK(x == cachedX);
        CHECK(y == cachedY);
        mouse->setX(100);
        mouse->getPosition(x, y);
        CHECK(x == cachedX);
        CHECK(y == cachedY);
    }
}

TEST_CASE("mouse.rejects_invalid_warp_and_button_values_and_restores_default_cursor") {
    auto* mouse = eve::mouse::Mouse::create();
    REQUIRE(mouse != nullptr);
    for (double coordinate : {std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN(),
                              double((std::numeric_limits<int>::max)()) + 1.0}) {
        bool rejected = false;
        try {
            mouse->setPosition(coordinate, 0.0);
        } catch (const eve::Exception&) {
            rejected = true;
        }
        CHECK(rejected);
    }
    CHECK(!mouse->isDown({-1, 0, 33, (std::numeric_limits<int>::max)()}));
    auto* arrow = mouse->getSystemCursor("ARROW");
    REQUIRE(arrow != nullptr);
    CHECK(mouse->getSystemCursor("ARROW") == arrow);
    mouse->setCursor(arrow);
    CHECK(mouse->getCursor() == arrow);
    mouse->setCursor(nullptr);
    CHECK(mouse->getCursor() == nullptr);
}

TEST_CASE("mouse.custom_cursor_owns_native_pixels_and_restores_default") {
    auto* mouse = eve::mouse::Mouse::create();
    REQUIRE(mouse != nullptr);
    std::unique_ptr<eve::mouse::Cursor> cursor;
    {
        eve::image::ImageData image(16, 16, "RGBA8");
        CHECK_THROWS((std::unique_ptr<eve::mouse::Cursor>{mouse->newCursor(nullptr, 0, 0)}, false));
        CHECK_THROWS((std::unique_ptr<eve::mouse::Cursor>{mouse->newCursor(&image, 16, 0)}, false));
        eve::image::ImageData widePixels(16, 16, "RGBA16");
        CHECK_THROWS((std::unique_ptr<eve::mouse::Cursor>{mouse->newCursor(&widePixels, 0, 0)}, false));
        cursor.reset(mouse->newCursor(&image, 3, 4));
    }
    REQUIRE(cursor != nullptr);
    REQUIRE(cursor->isCustom());
    REQUIRE(cursor->getHandle() != nullptr);
    mouse->setCursor(cursor.get());
    CHECK(mouse->getCursor() == cursor.get());
    CHECK(SDL_GetCursor() == cursor->getHandle());
    mouse->setCursor();
    CHECK(mouse->getCursor() == nullptr);
    CHECK(SDL_GetCursor() == SDL_GetDefaultCursor());
}
#endif
