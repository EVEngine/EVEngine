// eve-test-policy:
// {"schema":"evengine.test-policy","version":1,"module":"touch","cases":{"script-binding":["touch.runtime.squirrelBindings"]}}
#include <SDL2/SDL_events.h>
#include <simplesquirrel/simplesquirrel.hpp>
#include "platform_event/PlatformEventSink.h"
#include "touch/sdl/Touch.h"
#include "zeroerr/assert.h"
#include "zeroerr/unittest.h"

TEST_CASE("touch.runtime.sdlControlsAndFocusLoss") {
    eve::touch::sdl::Touch touch;
    touch.onEvent(SDL_FINGERDOWN, {1, 10, 10, 0, 0, 1});
    touch.onEvent(SDL_FINGERUP, {1, 10, 10, 0, 0, 0});
    touch.updateGestures();
    REQUIRE(touch.getTouches().empty());
    REQUIRE(!touch.getGestures().empty());
    REQUIRE(touch.getGestures().front().kind == eve::touch::GestureKind::Tap);
    REQUIRE(touch.joystick().configure({0, 0, 200, 200}, 0, false) == eve::touch::TouchAdmission::Accepted);
    touch.enableControls(true);
    touch.onEvent(SDL_FINGERDOWN, {2, 100, 100, 0, 0, 1});
    touch.onEvent(SDL_FINGERMOTION, {2, 180, 100, 80, 0, 1});
    REQUIRE(touch.joystick().active());
    REQUIRE(touch.joystick().axis().x > .7);
    SDL_Event focus{};
    focus.type         = SDL_WINDOWEVENT;
    focus.window.event = SDL_WINDOWEVENT_FOCUS_LOST;
    eve::cap::forEach<eve::platform_event::IPlatformEventSink>(
        [&](auto* sink) { (void)sink->shouldConsumePlatformEvent(&focus); });
    REQUIRE(!touch.joystick().active());
    REQUIRE(touch.getTouches().empty());
    touch.updateGestures();
    REQUIRE(touch.getGestures().empty());
}
TEST_CASE("touch.runtime.squirrelBindings") {
    ssq::VM vm(2048, ssq::Libs::ALL);
    auto    eve = vm.addTable("eve");
    // Use the production factory's public Touch type tag, which bound methods require.
    eve::touch::Touch::expose(eve);
    eve.addFunc("injectTap", [](eve::touch::Touch* t) {
        auto& backend = dynamic_cast<eve::touch::sdl::Touch&>(*t);
        backend.onEvent(SDL_FINGERDOWN, {10, 500, 300, 0, 0, 1});
        backend.onEvent(SDL_FINGERUP, {10, 500, 300, 0, 0, 0});
    });
    vm.run(vm.compileSource(R"(
        local t=eve.Touch();
        t.configureGestures(12.0,0.3,0.35,0.6,0.5,60.0);
        t.defineGesture("triple", "ttt", 0.4);
        assert(t.removeGesture("triple")==0);
        assert(t.removeGesture("triple")==1);
        t.configureJoystick(0.0,0.0,200.0,200.0,0.15,false);
        t.configureButton(300.0,0.0,100.0,100.0);
        t.enableControls(true);
        t.updateGestures();
        assert(t.getGestureCount()==0);
        assert(t.getJoystickX()==0.0 && !t.isJoystickActive());
        assert(!t.isButtonPressed() && t.takeButtonClicks()==0);
        local rejected=false;
        try { t.defineGesture("bad","?",0.4); } catch(e) { rejected=true; }
        assert(rejected);
        eve.injectTap(t);
        t.updateGestures();
        assert(t.getGestureCount()==1 && t.getGestureKind(0)==0);
        assert(t.getGesturePhase(0)==4 && t.getGestureX(0)==500.0);
        assert(t.getGestureY(0)==300.0 && t.getGestureScale(0)==1.0);
        assert(t.getGestureAngle(0)==0.0 && t.getGestureDX(0)==0.0);
        assert(t.getGestureDY(0)==0.0 && t.getGestureVelocityX(0)==0.0);
        assert(t.getGestureVelocityY(0)==0.0 && t.getGestureCustomName(0)=="");
        assert(t.getDroppedGestureCount()==0);
        t.cancelGestures();
    )"));
}

TEST_CASE("touch.runtime.sinkOwnerPresentAndAbsent") {
    SDL_Event finger{};
    finger.type             = SDL_FINGERDOWN;
    finger.tfinger.fingerId = 99;
    finger.tfinger.x        = .5f;
    finger.tfinger.y        = .5f;
    auto dispatch           = [&]() {
        return eve::cap::forEachUntil<eve::platform_event::IPlatformEventSink>(
            [&](auto* sink) { return sink->shouldConsumePlatformEvent(&finger); });
    };
    {
        eve::touch::sdl::Touch owner;
        REQUIRE(dispatch());
        REQUIRE(owner.getTouchCount() == 1);
        SDL_Event background{};
        background.type = SDL_APP_WILLENTERBACKGROUND;
        eve::cap::forEach<eve::platform_event::IPlatformEventSink>(
            [&](auto* sink) { (void)sink->shouldConsumePlatformEvent(&background); });
        REQUIRE(owner.getTouchCount() == 0);
    }
    REQUIRE(!dispatch());
}
