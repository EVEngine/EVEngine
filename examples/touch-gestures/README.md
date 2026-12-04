# Touch gestures and controls

Run `make run/win32-debug GAME=examples/touch-gestures` (or the corresponding Linux/macOS target).
A touchscreen is required for interactive input; mouse events are not fabricated as touches.

- Drag the lower left joystick to move the square; the lower right button resets its position.
- Tap/double tap changes the tint, long tap changes size, pan moves it, pinch changes size.
- Tap then swipe within one second fires the custom gesture and changes tint.
- Recognition also exposes rotation in radians and swipe velocity through the API.

See `docs/usr/modules/touch.md` for event phases, input coordinates and custom sequences.
For headless launch validation use `MIN_RUN_SECONDS=2 bash scripts/smoke_examples.sh touch-gestures`.
