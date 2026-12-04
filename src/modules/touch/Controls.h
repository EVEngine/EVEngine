#pragma once
#include "touch/Gestures.h"

namespace eve::touch {
/** @brief Control hit-test bounds in window pixels. */
struct TouchBounds {
    double x = 0, y = 0, width = 100, height = 100;
    /** @brief Whether the inclusive rectangle contains this pixel position. */
    [[nodiscard]] bool contains(TouchPoint p) const {
        return p.x >= x && p.y >= y && p.x <= x + width && p.y <= y + height;
    }
};
/** @brief Whether a control captured, updated, released or ignored an input sample. */
enum class ControlResponse { Ignored, Captured, Updated, Released };
/**
 * @brief Owner-thread virtual joystick; caller owns rendering and input routing.
 * @note Values own all state, invoke no callbacks and retain no borrowed objects.
 * Route samples to controls before gestures and omit captured samples from gesture input.
 * Capture lasts through up/cancel even outside bounds; cancel on focus loss or teardown.
 */
class TouchJoystick {
public:
    /** @brief Validate and set bounds/dead zone; invalid input leaves state unchanged, success resets capture. */
    [[nodiscard]] TouchAdmission configure(TouchBounds bounds, double deadZone, bool floating) {
        if (!std::isfinite(bounds.x) || !std::isfinite(bounds.y) || !std::isfinite(bounds.width) ||
            !std::isfinite(bounds.height) || bounds.width <= 0 || bounds.height <= 0 || !std::isfinite(deadZone) ||
            deadZone < 0 || deadZone >= 1)
            return TouchAdmission::InvalidInput;
        bounds_   = bounds;
        deadZone_ = deadZone;
        floating_ = floating;
        cancel();
        return TouchAdmission::Accepted;
    }
    /** @brief Route a sample; capture the first finger inside bounds and ignore other fingers. */
    [[nodiscard]] ControlResponse submit(const ContactSample& s) {
        if (!std::isfinite(s.position.x) || !std::isfinite(s.position.y)) return ControlResponse::Ignored;
        if (s.phase == ContactPhase::Down) {
            if (finger_ || !bounds_.contains(s.position)) return ControlResponse::Ignored;
            finger_ = s.id;
            origin_ =
                floating_ ? s.position : TouchPoint{bounds_.x + bounds_.width / 2, bounds_.y + bounds_.height / 2};
            update(s.position);
            return ControlResponse::Captured;
        }
        if (!finger_ || *finger_ != s.id) return ControlResponse::Ignored;
        if (s.phase == ContactPhase::Up || s.phase == ContactPhase::Cancel) {
            cancel();
            return ControlResponse::Released;
        }
        if (s.phase != ContactPhase::Move) return ControlResponse::Ignored;
        update(s.position);
        return ControlResponse::Updated;
    }
    /** @brief Release capture and return axis to neutral. */
    void cancel() {
        finger_.reset();
        axis_ = {};
    }
    /** @brief Owning normalized axis snapshot, radially clamped to length one with rescaled dead zone. */
    [[nodiscard]] TouchPoint axis() const { return axis_; }
    /** @brief Whether a finger is captured. */
    [[nodiscard]] bool active() const { return finger_.has_value(); }
    /** @brief Owning visual base-center snapshot. */
    [[nodiscard]] TouchPoint origin() const { return origin_; }

private:
    TouchBounds            bounds_;
    double                 deadZone_ = .15;
    bool                   floating_ = false;
    std::optional<int64_t> finger_;
    TouchPoint             origin_{50, 50}, axis_;
    void                   update(TouchPoint p) {
        const double     radius = std::min(bounds_.width, bounds_.height) / 2;
        const TouchPoint v{(p.x - origin_.x) / radius, (p.y - origin_.y) / radius};
        const double     length = std::hypot(v.x, v.y);
        if (length <= deadZone_) {
            axis_ = {};
            return;
        }
        const double magnitude = (std::min(length, 1.0) - deadZone_) / (1 - deadZone_);
        axis_                  = {v.x / length * magnitude, v.y / length * magnitude};
    }
};
/** @brief Owner-thread screen button; release outside or cancel does not click; no callbacks or retained pointers. */
class TouchButton {
public:
    /** @brief Configure valid hit-test bounds atomically; success resets capture and pending clicks. */
    [[nodiscard]] TouchAdmission configure(TouchBounds bounds) {
        TouchJoystick validator;
        const auto    status = validator.configure(bounds, 0, false);
        if (status != TouchAdmission::Accepted) return status;
        bounds_ = bounds;
        cancel();
        clicks_ = 0;
        return status;
    }
    /** @brief Capture one finger; return the routing outcome. Up inside increments pending clicks. */
    [[nodiscard]] ControlResponse submit(const ContactSample& s) {
        if (!std::isfinite(s.position.x) || !std::isfinite(s.position.y)) return ControlResponse::Ignored;
        if (s.phase == ContactPhase::Down) {
            if (finger_ || !bounds_.contains(s.position)) return ControlResponse::Ignored;
            finger_  = s.id;
            pressed_ = true;
            return ControlResponse::Captured;
        }
        if (!finger_ || *finger_ != s.id) return ControlResponse::Ignored;
        if (s.phase == ContactPhase::Up || s.phase == ContactPhase::Cancel) {
            if (s.phase == ContactPhase::Up && bounds_.contains(s.position)) ++clicks_;
            cancel();
            return ControlResponse::Released;
        }
        if (s.phase != ContactPhase::Move) return ControlResponse::Ignored;
        pressed_ = bounds_.contains(s.position);
        return ControlResponse::Updated;
    }
    /** @brief Clear capture without generating a click. */
    void cancel() {
        finger_.reset();
        pressed_ = false;
    }
    /** @brief Whether the captured finger is currently inside the button. */
    [[nodiscard]] bool isPressed() const { return pressed_; }
    /** @brief Transfer pending click count once. */
    [[nodiscard]] uint64_t takeClicks() { return std::exchange(clicks_, 0); }

private:
    TouchBounds            bounds_;
    std::optional<int64_t> finger_;
    bool                   pressed_ = false;
    uint64_t               clicks_  = 0;
};
}  // namespace eve::touch
