// Touch input needs a touchscreen; no synthetic mouse-to-touch conversion.
persist gestureTouch = null
persist targetX = 440.0
persist targetY = 260.0
persist targetSize = 64.0
persist targetTint = 0.5

eve_init = function() {
    gestureTouch = eve.Touch();
    gestureTouch.configureJoystick(24.0, 400.0, 192.0, 192.0, 0.15, false);
    gestureTouch.configureButton(760.0, 440.0, 144.0, 112.0);
    gestureTouch.enableControls(true);
    gestureTouch.defineGesture("tap then swipe", "ts", 1.0);
    gfx.setBackgroundColor(0.04, 0.06, 0.10, 1.0);
};

eve_update = function(dt) {
    gestureTouch.updateGestures();
    targetX += gestureTouch.getJoystickX() * 160.0 * dt;
    targetY += gestureTouch.getJoystickY() * 160.0 * dt;
    if (gestureTouch.takeButtonClicks() > 0) { targetX = 440.0; targetY = 260.0; }
    for (local i = 0; i < gestureTouch.getGestureCount(); ++i) {
        local kind = gestureTouch.getGestureKind(i);
        local phase = gestureTouch.getGesturePhase(i);
        if (kind == 0) targetTint = 0.8;
        if (kind == 1) targetTint = 0.3;
        if (kind == 2) targetSize = 96.0;
        if (kind == 3 && phase == 1) {
            targetX += gestureTouch.getGestureDX(i);
            targetY += gestureTouch.getGestureDY(i);
        }
        if (kind == 5 && phase == 1) {
            // Scale is relative to pair start; it is not a frame multiplier.
            targetSize = 64.0 * gestureTouch.getGestureScale(i);
            if (targetSize < 16.0) targetSize = 16.0;
            if (targetSize > 240.0) targetSize = 240.0;
        }
        if (kind == 7) targetTint = 1.0;
    }
};

eve_render = function() {
    gfx.clear();
    gfx.drawSolidRect(targetX, targetY, targetSize, targetSize, 0.25, targetTint, 0.95, 1.0);
    gfx.drawSolidRect(24.0, 400.0, 192.0, 192.0, 0.12, 0.18, 0.27, 1.0);
    gfx.drawSolidRect(96.0 + gestureTouch.getJoystickX() * 72.0,
                      472.0 + gestureTouch.getJoystickY() * 72.0,
                      48.0, 48.0, 0.3, 0.8, 1.0, 1.0);
    gfx.drawSolidRect(760.0, 440.0, 144.0, 112.0,
                      gestureTouch.isButtonPressed() ? 1.0 : 0.35, 0.4, 0.5, 1.0);
};
