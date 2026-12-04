# Physics

[中文完整手册](../../../usr/modules/physics.md) · [Module handbook](../MODULES.md)

Use `eve.Physics()` to create 2D or 3D worlds. The 2D script API uses pixel coordinates and converts them to physics units using the meter scale. 3D positions and shape dimensions are in meters, and +Y is up.

## Create and step a 2D world

Create the world and bodies during initialization. Pass the elapsed time in seconds to `world.update(dt)` from your update callback. Read the resulting transforms for rendering after the update.

```squirrel
local physics = eve.Physics();
physics.setMeter(30.0);
local world = physics.newWorld(0, 980, true);
local body = world.newBody("dynamic", 100, 60);
body.newRectangleFixture(32, 32, 1.0, 0.3, 0.1);
```

## Create a 3D world

```squirrel
local physics = eve.Physics();
local world = physics.newWorld3D(0, -9.8, 0, true);
local ground = world.newBody("static", 0, -1, 0);
ground.newBoxShape(20, 2, 20, 0.0, 0.5, 0.0);
local box = world.newBody("dynamic", 0, 4, 0);
box.newBoxShape(1, 1, 1, 1.0, 0.3, 0.1);
```

In 3D, box dimensions describe full extents. Use an overlap query to test the current volume and a shape cast to test movement along a path. Read hit details only after verifying that the cast returned a hit.

For joint limits, collision filters, contact callbacks, and ownership rules, see the [full physics guide in Chinese](../../../usr/modules/physics.md). Offline playback and render integration are covered in the [physics bake guide in Chinese](../../../usr/modules/physics_bake.md).
