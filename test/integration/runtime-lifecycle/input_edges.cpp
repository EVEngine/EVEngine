// clang-format off
/* eve-test-policy:
{"schema":"evengine.test-policy","version":1,"module":"keyboard","modules":["mouse","platform_event"],"default":"runtime-lifecycle"}
*/
// clang-format on
#include <SDL2/SDL.h>
#include "common/Capability.h"
#include "common/InputInjection.h"
#include "keyboard/Keyboard.h"
#include "mouse/Mouse.h"
#include "platform_event/PlatformEvent.h"
#include "zeroerr/assert.h"
#include "zeroerr/unittest.h"

namespace {
void pushKey(bool down, bool repeat = false) {
    SDL_Event event{};
    event.type                = down ? SDL_KEYDOWN : SDL_KEYUP;
    event.key.keysym.sym      = SDLK_RETURN;
    event.key.keysym.scancode = SDL_SCANCODE_RETURN;
    event.key.repeat          = repeat;
    REQUIRE_EQ(SDL_PushEvent(&event), 1);
}
void pushRight(bool down) {
    SDL_Event event{};
    event.type          = down ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP;
    event.button.button = SDL_BUTTON_RIGHT;
    REQUIRE_EQ(SDL_PushEvent(&event), 1);
}
}  // namespace

TEST_CASE("keyboard.inputEdgesKeepShortPulsesAcrossHostRates") {
    auto* keyboard = eve::keyboard::Keyboard::create();
    auto* mouse    = eve::mouse::Mouse::create();
    auto* events   = eve::platform_event::PlatformEvent::create();
    keyboard->setKeyRepeat(true);
    // Virtual time in 1/6000 seconds gives exact millisecond and frame boundaries.
    // Exercise the real SDL queue and sink dispatch without relying on OS sleep precision.
    for (int hz : {5, 15, 30, 60}) {
        for (int ms : {20, 50, 100, 200}) {
            int keys = 0, buttons = 0, nextPress = 0, nextRelease = 0;
            for (int now = 0; now <= 20 * 1800; now += 6000 / hz) {
                while (nextRelease < 20 || nextPress < 20) {
                    const int down = nextPress < 20 ? 1 + nextPress * 1800 : 40000;
                    const int up   = nextRelease < 20 ? 1 + nextRelease * 1800 + ms * 6 : 40000;
                    if (down > now && up > now) break;
                    if (down < up) {
                        pushKey(true);
                        pushKey(true, true);
                        pushRight(true);
                        ++nextPress;
                    } else {
                        pushKey(false);
                        pushRight(false);
                        ++nextRelease;
                    }
                }
                events->pump();
                const int presses = keyboard->pressCount("Return");
                keys += presses;
                buttons += mouse->pressCount(2);
                REQUIRE_EQ(keyboard->pressCount("Return"), presses);
                REQUIRE_EQ(mouse->pressCount(3), 0);
                REQUIRE_EQ(keys, nextPress);
                REQUIRE_EQ(buttons, nextPress);
            }
            REQUIRE_EQ(keys, 20);
            REQUIRE_EQ(buttons, 20);
        }
    }
    pushKey(true);
    pushRight(true);
    SDL_Event focus{};
    focus.type         = SDL_WINDOWEVENT;
    focus.window.event = SDL_WINDOWEVENT_FOCUS_LOST;
    REQUIRE_EQ(SDL_PushEvent(&focus), 1);
    events->pump();
    CHECK_EQ(keyboard->pressCount("Return"), 0);
    CHECK_EQ(mouse->pressCount(2), 0);
}

TEST_CASE("keyboard.injectedHoldFollowsPumpReleaseAndFocusLoss") {
    auto* keyboard = eve::keyboard::Keyboard::create();
    auto* events   = eve::platform_event::PlatformEvent::create();
    auto* input    = eve::cap::query<eve::IInputInjection>();
    REQUIRE(input != nullptr);
    REQUIRE(input->injectKey("Right", true).ok());
    events->pump();
    REQUIRE(keyboard->isDown("Right"));
    events->pump();
    REQUIRE(keyboard->isScancodeDown("Right"));
    REQUIRE_EQ(keyboard->pressCount("Right"), 0);
    REQUIRE(input->injectKey("Right", false).ok());
    events->pump();
    REQUIRE(!keyboard->isDown("Right"));
    REQUIRE(input->injectKey("Right", true).ok());
    SDL_Event focus{};
    focus.type         = SDL_WINDOWEVENT;
    focus.window.event = SDL_WINDOWEVENT_FOCUS_LOST;
    REQUIRE_EQ(SDL_PushEvent(&focus), 1);
    events->pump();
    REQUIRE(!keyboard->isScancodeDown("Right"));
}

TEST_CASE("mouse.injectedPointerTracksCoordinatesHoldAndMotion") {
    auto* mouse  = eve::mouse::Mouse::create();
    auto* events = eve::platform_event::PlatformEvent::create();
    auto* input  = eve::cap::query<eve::IInputInjection>();
    REQUIRE(input != nullptr);
    events->pump();
    mouse->getMovementX();
    REQUIRE(input->injectMouseButton(SDL_BUTTON_RIGHT, true, 10, 20).ok());
    REQUIRE(input->injectMouseMove(15, 18, 5, -2).ok());
    events->pump();
    CHECK_EQ(mouse->getX(), 15);
    CHECK_EQ(mouse->getY(), 18);
    CHECK(mouse->isDown({2}));
    CHECK_EQ(mouse->pressCount(2), 1);
    CHECK_EQ(mouse->getMovementX(), 5);
    CHECK_EQ(mouse->getMovementY(), -2);
    CHECK_EQ(mouse->getMovementX(), 0);
    CHECK_EQ(mouse->getMovementY(), 0);
    events->pump();
    CHECK(mouse->isDown({2}));
    REQUIRE(input->injectMouseButton(SDL_BUTTON_RIGHT, false, 23, 31).ok());
    events->pump();
    CHECK(!mouse->isDown({2}));
    CHECK_EQ(mouse->getX(), 23);
    CHECK_EQ(mouse->getY(), 31);
}
