# Mouse

[中文](../../../usr/modules/mouse.md) · [Module handbook](../MODULES.md)

**Script constructor:** `eve.Mouse()`. The usual game instance is `mouse`.

```squirrel
local mx = mouse.getX();
local my = mouse.getY();
if (mouse.isDown("left")) fireAt(mx, my);
```

`fireAt` is your game's function. Coordinates are in window space; transform them with the current camera before testing world objects. Use `ui.wantCaptureMouse()` to avoid sending UI interactions to gameplay.

Use the lowercase names `left`, `right`, `middle`, `x1`, and `x2` with script `isDown`, `pressCount`, and MCP `mouse_button.button`. Unknown names raise an error. Existing integer indices remain supported.

## Cursor visibility and relative motion

Use `setVisible(bool)` / `isVisible()` for visibility. For first-person control:

```squirrel
local enabled = mouse.setRelativeMode(true);
if (!enabled.ok) print(enabled.diagnostics[0].message + "\n");
// Restore absolute mode when leaving first-person control.
local disabled = mouse.setRelativeMode(false);
if (!disabled.ok) print(disabled.diagnostics[0].message + "\n");
```

SDL can reject relative mode when a window lacks focus. The result reports success in `ok` and explains a rejection in `diagnostics`. On Windows, repeatedly warping the pointer to the center can create reverse movement and make the camera snap back.

During `eve_update`, read `getMovementX()` **before** `getMovementY()`: the X read fetches relative motion and latches Y. `setGrabbed(bool)` controls window capture; behavior differs by platform.

## Wheel snapshots

`getWheelX()` / `getWheelY()` report accumulated deltas from the latest completed event pump. Direction is normalized for flipped events; newer SDL versions preserve precise scrolling. Multiple reads in a frame do not consume the input. The next pump with no wheel events clears the values. Read on the event thread during update. UI-captured events are excluded from the gameplay snapshot.

See [API conventions](../API-CONVENTIONS.md). [Source](../../../../src/modules/mouse/).

### `mouse.pressCount`

Counts button-down events. EV indices are 1 left, 2 right, 3 middle. The low-level MCP mouse injection accepts SDL indices (3 right, 2 middle). Read it in `eve_update`. Two taps in one host pump return 2, including taps already released. Repeated reads return the same count. The next pump replaces it, including while paused. Focus loss, soft restart and script reload clear old edges.
