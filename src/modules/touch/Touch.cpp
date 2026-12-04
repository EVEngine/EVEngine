#include "touch/Touch.h"
#include <SDL2/SDL_timer.h>
#include <simplesquirrel/simplesquirrel.hpp>
#include "common/Exception.h"
#include "touch/sdl/Touch.h"
namespace eve::touch {

Module_IMPL(Touch, new sdl::Touch());

double Touch::getTouchX(int index) const {
    const auto &touches = getTouches();
    if (index < 0 || index >= int(touches.size()))
        throw Exception("Touch index out of range");
    return touches[size_t(index)].x;
}

double Touch::getTouchY(int index) const {
    const auto &touches = getTouches();
    if (index < 0 || index >= int(touches.size()))
        throw Exception("Touch index out of range");
    return touches[size_t(index)].y;
}


void Touch::updateGestures() {
    const auto status = gestures_.advance(static_cast<double>(SDL_GetPerformanceCounter()) /
                                          static_cast<double>(SDL_GetPerformanceFrequency()));
    if (status != TouchAdmission::Accepted) throw Exception("Invalid touch clock");
    gestureFrame_ = gestures_.drain();
}
void Touch::cancelGestures() {
    gestures_.cancel();
    joystick_.cancel();
    button_.cancel();
}
void Touch::enableControls(bool enabled) {
    if (controlsEnabled_ == enabled) return;
    cancelGestures();
    controlsEnabled_ = enabled;
}
TouchAdmission Touch::submitContact(const ContactSample& sample) {
    if (controlsEnabled_) {
        if (joystick_.submit(sample) != ControlResponse::Ignored) return TouchAdmission::Accepted;
        if (button_.submit(sample) != ControlResponse::Ignored) return TouchAdmission::Accepted;
    }
    return gestures_.submit(sample);
}
namespace {
const GestureEvent& eventAt(const Touch& touch, int index) {
    const auto& events = touch.getGestures();
    if (index < 0 || static_cast<size_t>(index) >= events.size()) throw Exception("Gesture index out of range");
    return events[static_cast<size_t>(index)];
}
}  // namespace
void Touch::expose(ssq::Table& table) {
    auto cls = table.addClass(name, Touch::create, false);
    expose(cls);
}

void Touch::expose(ssq::Class& cls) {
    cls.addFunc("getName", &Touch::getName);
    cls.addFunc("updateGestures", &Touch::updateGestures);
    cls.addFunc("configureGestures", [](Touch* t, float slop, float tap, float doubleTap, float longTap,
                                        float swipeTime, float swipeDistance) {
        if (t->gestures().configure({slop, tap, doubleTap, longTap, swipeTime, swipeDistance}) !=
            TouchAdmission::Accepted)
            throw Exception("Invalid gesture thresholds");
    });
    cls.addFunc("cancelGestures", &Touch::cancelGestures);
    cls.addFunc("enableControls", &Touch::enableControls);
    cls.addFunc("getGestureCount", [](Touch* t) { return static_cast<int>(t->getGestures().size()); });
    cls.addFunc("getGestureKind", [](Touch* t, int i) { return static_cast<int>(eventAt(*t, i).kind); });
    cls.addFunc("getGesturePhase", [](Touch* t, int i) { return static_cast<int>(eventAt(*t, i).phase); });
    cls.addFunc("getGestureX", [](Touch* t, int i) { return static_cast<float>(eventAt(*t, i).position.x); });
    cls.addFunc("getGestureY", [](Touch* t, int i) { return static_cast<float>(eventAt(*t, i).position.y); });
    cls.addFunc("getGestureDX", [](Touch* t, int i) { return static_cast<float>(eventAt(*t, i).delta.x); });
    cls.addFunc("getGestureDY", [](Touch* t, int i) { return static_cast<float>(eventAt(*t, i).delta.y); });
    cls.addFunc("getGestureVelocityX", [](Touch* t, int i) { return static_cast<float>(eventAt(*t, i).velocity.x); });
    cls.addFunc("getGestureVelocityY", [](Touch* t, int i) { return static_cast<float>(eventAt(*t, i).velocity.y); });
    cls.addFunc("getGestureScale", [](Touch* t, int i) { return static_cast<float>(eventAt(*t, i).scale); });
    cls.addFunc("getGestureAngle", [](Touch* t, int i) { return static_cast<float>(eventAt(*t, i).angle); });
    cls.addFunc("getGestureCustomName", [](Touch* t, int i) { return eventAt(*t, i).custom; });
    cls.addFunc("getDroppedGestureCount", [](Touch* t) { return static_cast<int64_t>(t->gestures().droppedEvents()); });
    cls.addFunc("defineGesture", [](Touch* t, std::string gestureName, std::string sequence, float gap) {
        std::vector<GestureKind> kinds;
        for (char c : sequence) {
            switch (c) {
                case 't': kinds.push_back(GestureKind::Tap); break;
                case 'd': kinds.push_back(GestureKind::DoubleTap); break;
                case 'l': kinds.push_back(GestureKind::LongTap); break;
                case 's': kinds.push_back(GestureKind::Swipe); break;
                default: throw Exception("Gesture sequence expects t/d/l/s");
            }
        }
        const auto status = t->gestures().define(std::move(gestureName), std::move(kinds), gap);
        if (status != TouchAdmission::Accepted) throw Exception("Invalid, duplicate or full gesture definition");
    });
    cls.addFunc("removeGesture", [](Touch* t, std::string gestureName) {
        return static_cast<int>(t->gestures().removeDefinition(gestureName));
    });
    cls.addFunc("configureJoystick", [](Touch* t, float x, float y, float w, float h, float deadZone, bool floating) {
        if (t->joystick().configure({x, y, w, h}, deadZone, floating) != TouchAdmission::Accepted)
            throw Exception("Invalid joystick bounds or dead zone");
    });
    cls.addFunc("configureButton", [](Touch* t, float x, float y, float w, float h) {
        if (t->button().configure({x, y, w, h}) != TouchAdmission::Accepted) throw Exception("Invalid button bounds");
    });
    cls.addFunc("getJoystickX", [](Touch* t) { return static_cast<float>(t->joystick().axis().x); });
    cls.addFunc("getJoystickY", [](Touch* t) { return static_cast<float>(t->joystick().axis().y); });
    cls.addFunc("isJoystickActive", [](Touch* t) { return t->joystick().active(); });
    cls.addFunc("isButtonPressed", [](Touch* t) { return t->button().isPressed(); });
    cls.addFunc("takeButtonClicks", [](Touch* t) { return static_cast<int64_t>(t->button().takeClicks()); });

    cls.addFunc("getTouchCount", &Touch::getTouchCount);
    cls.addFunc("getTouchX", [](Touch *t, int index) -> float {
        return t ? float(t->getTouchX(index)) : 0.f;
    });
    cls.addFunc("getTouchY", [](Touch *t, int index) -> float {
        return t ? float(t->getTouchY(index)) : 0.f;
    });
}

}