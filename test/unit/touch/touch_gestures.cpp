#include <limits>
#include "touch/Controls.h"
#include "touch/Gestures.h"
#include "zeroerr/assert.h"
#include "zeroerr/unittest.h"
using namespace eve::touch;
namespace {
void sample(GestureRecognizer& g, ContactPhase phase, int64_t id, double x, double y, double time) {
    REQUIRE(g.submit({phase, id, {x, y}, time}) == TouchAdmission::Accepted);
}
size_t count(const std::vector<GestureEvent>& events, GestureKind kind, GesturePhase phase = GesturePhase::Completed) {
    return static_cast<size_t>(
        std::count_if(events.begin(), events.end(), [&](const auto& e) { return e.kind == kind && e.phase == phase; }));
}
}  // namespace
TEST_CASE("touch.gestures.tapDoubleAndLong") {
    GestureRecognizer g;
    sample(g, ContactPhase::Down, 1, 10, 10, 0);
    sample(g, ContactPhase::Up, 1, 10, 10, .1);
    sample(g, ContactPhase::Down, 2, 11, 11, .2);
    sample(g, ContactPhase::Up, 2, 11, 11, .3);
    auto events = g.drain();
    REQUIRE(count(events, GestureKind::Tap) == 2);
    REQUIRE(count(events, GestureKind::DoubleTap) == 1);
    REQUIRE(g.drain().empty());
    sample(g, ContactPhase::Down, 1, 10, 10, 1);
    REQUIRE(g.advance(1.7) == TouchAdmission::Accepted);
    REQUIRE(g.advance(2) == TouchAdmission::Accepted);
    sample(g, ContactPhase::Up, 1, 10, 10, 2.1);
    events = g.drain();
    REQUIRE(count(events, GestureKind::LongTap) == 1);
    REQUIRE(count(events, GestureKind::Tap) == 0);
}
TEST_CASE("touch.gestures.panSwipeCancelAndValidation") {
    GestureRecognizer g;
    sample(g, ContactPhase::Down, 1, 0, 0, 0);
    sample(g, ContactPhase::Move, 1, 40, 0, .1);
    REQUIRE(g.submit({ContactPhase::Move, 1, {80, 0}, .05}) == TouchAdmission::InvalidTime);
    REQUIRE(g.submit({ContactPhase::Up, 2, {80, 0}, .2}) == TouchAdmission::UnknownContact);
    sample(g, ContactPhase::Up, 1, 100, 0, .2);
    auto events = g.drain();
    REQUIRE(count(events, GestureKind::Pan, GesturePhase::Began) == 1);
    REQUIRE(count(events, GestureKind::Pan, GesturePhase::Ended) == 1);
    REQUIRE(count(events, GestureKind::Swipe) == 1);
    REQUIRE(std::abs(events.back().velocity.x - 500) < 1e-6);
    sample(g, ContactPhase::Down, 1, 0, 0, 1);
    sample(g, ContactPhase::Move, 1, 100, 0, 1.1);
    g.cancel();
    events = g.drain();
    REQUIRE(count(events, GestureKind::Pan, GesturePhase::Cancelled) == 1);
    REQUIRE(count(events, GestureKind::Swipe) == 0);
    REQUIRE(g.advance(std::numeric_limits<double>::quiet_NaN()) == TouchAdmission::InvalidInput);
}
TEST_CASE("touch.gestures.zoomRotateAndPairSwitch") {
    GestureRecognizer g;
    sample(g, ContactPhase::Down, 1, 0, 0, 0);
    sample(g, ContactPhase::Down, 2, 100, 0, .1);
    sample(g, ContactPhase::Move, 2, 0, 200, .2);
    auto events = g.drain();
    REQUIRE(count(events, GestureKind::Zoom, GesturePhase::Began) == 1);
    REQUIRE(std::abs(events.back().scale - 2) < 1e-6);
    REQUIRE(std::abs(events.back().angle - 1.5707963267948966) < 1e-6);
    sample(g, ContactPhase::Down, 3, 200, 0, .3);
    sample(g, ContactPhase::Up, 1, 0, 0, .4);
    events = g.drain();
    REQUIRE(count(events, GestureKind::Zoom, GesturePhase::Ended) == 1);
    REQUIRE(count(events, GestureKind::Zoom, GesturePhase::Began) == 1);
    g.cancel();
    events = g.drain();
    REQUIRE(count(events, GestureKind::Rotate, GesturePhase::Cancelled) == 1);
    REQUIRE(count(events, GestureKind::Tap) == 0);
}
TEST_CASE("touch.gestures.customTimeoutOverflowAndIsolation") {
    GestureRecognizer g, other;
    REQUIRE(g.define("two taps", {GestureKind::Tap, GestureKind::Tap}, .5) == TouchAdmission::Accepted);
    REQUIRE(g.define("", {GestureKind::Tap}, .5) == TouchAdmission::InvalidInput);
    for (int i = 0; i < 2; ++i) {
        sample(g, ContactPhase::Down, 1, 0, 0, i * .2);
        sample(g, ContactPhase::Up, 1, 0, 0, i * .2 + .1);
    }
    auto events = g.drain();
    REQUIRE(count(events, GestureKind::Custom) == 1);
    REQUIRE(other.drain().empty());
    sample(g, ContactPhase::Down, 1, 0, 0, 1);
    sample(g, ContactPhase::Up, 1, 0, 0, 1.1);
    sample(g, ContactPhase::Down, 1, 0, 0, 3);
    sample(g, ContactPhase::Up, 1, 0, 0, 3.1);
    REQUIRE(count(g.drain(), GestureKind::Custom) == 0);
    sample(g, ContactPhase::Down, 1, 0, 0, 4);
    for (int i = 1; i <= 300; ++i) sample(g, ContactPhase::Move, 1, i * 20, 0, 4 + i * .01);
    REQUIRE(g.droppedEvents() > 0);
    REQUIRE(g.drain().size() == 256);
}
TEST_CASE("touch.controls.joystickCaptureDeadZoneAndCancel") {
    TouchJoystick j;
    REQUIRE(j.configure({0, 0, 200, 200}, .2, false) == TouchAdmission::Accepted);
    REQUIRE(j.submit({ContactPhase::Down, 1, {100, 100}, 0}) == ControlResponse::Captured);
    REQUIRE(j.submit({ContactPhase::Move, 1, {110, 100}, .1}) == ControlResponse::Updated);
    REQUIRE(j.axis().x == 0);
    REQUIRE(j.submit({ContactPhase::Down, 2, {100, 100}, .1}) == ControlResponse::Ignored);
    REQUIRE(j.submit({ContactPhase::Move, 1, {300, 300}, .2}) == ControlResponse::Updated);
    REQUIRE(std::abs(std::hypot(j.axis().x, j.axis().y) - 1) < 1e-6);
    REQUIRE(j.configure({0, 0, -1, 100}, .2, false) == TouchAdmission::InvalidInput);
    REQUIRE(j.active());
    j.cancel();
    REQUIRE(!j.active());
    REQUIRE(j.axis().x == 0);
    REQUIRE(j.configure({0, 0, 200, 200}, 0, true) == TouchAdmission::Accepted);
    REQUIRE(j.submit({ContactPhase::Down, 1, {20, 20}, 0}) == ControlResponse::Captured);
    REQUIRE(j.axis().x == 0);
    REQUIRE(j.origin().x == 20);
}
TEST_CASE("touch.controls.buttonReleaseOutsideAndMultipleFingers") {
    TouchButton b;
    REQUIRE(b.configure({0, 0, 100, 100}) == TouchAdmission::Accepted);
    REQUIRE(b.submit({ContactPhase::Down, 1, {50, 50}, 0}) == ControlResponse::Captured);
    REQUIRE(b.submit({ContactPhase::Up, 2, {50, 50}, 0}) == ControlResponse::Ignored);
    REQUIRE(b.isPressed());
    REQUIRE(b.submit({ContactPhase::Up, 1, {150, 50}, .1}) == ControlResponse::Released);
    REQUIRE(b.takeClicks() == 0);
    REQUIRE(b.submit({ContactPhase::Down, 1, {50, 50}, 1}) == ControlResponse::Captured);
    REQUIRE(b.submit({ContactPhase::Up, 1, {50, 50}, 1.1}) == ControlResponse::Released);
    REQUIRE(b.takeClicks() == 1);
    REQUIRE(b.takeClicks() == 0);
    REQUIRE(b.submit({ContactPhase::Down, 1, {50, 50}, 2}) == ControlResponse::Captured);
    b.cancel();
    REQUIRE(!b.isPressed());
    REQUIRE(b.takeClicks() == 0);
}

TEST_CASE("touch.gestures.thresholdsExcursionsAndTripleTap") {
    GestureRecognizer g;
    REQUIRE(g.configure({10, .2, .4, .7, .5, 50}) == TouchAdmission::Accepted);
    REQUIRE(g.configure({10, .8, .4, .7, .5, 50}) == TouchAdmission::InvalidInput);
    REQUIRE(g.define("triple", {GestureKind::Tap, GestureKind::Tap, GestureKind::Tap}, .4) == TouchAdmission::Accepted);
    for (int i = 0; i < 3; ++i) {
        sample(g, ContactPhase::Down, 1, 0, 0, i * .15);
        sample(g, ContactPhase::Up, 1, 0, 0, i * .15 + .05);
    }
    REQUIRE(count(g.drain(), GestureKind::Custom) == 1);
    sample(g, ContactPhase::Down, 1, 0, 0, 1);
    sample(g, ContactPhase::Move, 1, 30, 0, 1.1);
    sample(g, ContactPhase::Move, 1, 0, 0, 1.2);
    REQUIRE(g.advance(2) == TouchAdmission::Accepted);
    sample(g, ContactPhase::Up, 1, 0, 0, 2.1);
    auto events = g.drain();
    REQUIRE(count(events, GestureKind::Tap) == 0);
    REQUIRE(count(events, GestureKind::LongTap) == 0);
    REQUIRE(count(events, GestureKind::Pan, GesturePhase::Ended) == 1);
}
TEST_CASE("touch.gestures.invalidSamplesCapacityAndCoincidentPair") {
    GestureRecognizer g;
    REQUIRE(g.submit({static_cast<ContactPhase>(99), 1, {0, 0}, 0}) == TouchAdmission::InvalidInput);
    REQUIRE(g.submit({ContactPhase::Down, 1, {std::numeric_limits<double>::infinity(), 0}, 0}) ==
            TouchAdmission::InvalidInput);
    sample(g, ContactPhase::Down, 1, 0, 0, 0);
    REQUIRE(g.submit({ContactPhase::Down, 1, {0, 0}, 0}) == TouchAdmission::DuplicateContact);
    sample(g, ContactPhase::Down, 2, 0, 0, 0);
    REQUIRE(g.drain().empty());
    sample(g, ContactPhase::Move, 2, 100, 0, .1);
    REQUIRE(count(g.drain(), GestureKind::Zoom, GesturePhase::Began) == 1);
    for (int64_t id = 3; id <= 16; ++id) sample(g, ContactPhase::Down, id, 200, 200, .1);
    REQUIRE(g.submit({ContactPhase::Down, 17, {300, 300}, .1}) == TouchAdmission::CapacityExceeded);
    g.cancel();
    REQUIRE(g.submit({ContactPhase::Up, 1, {0, 0}, .2}) == TouchAdmission::UnknownContact);
}
