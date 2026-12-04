# Animation

[中文完整手册](../../../usr/modules/animation.md) · [Module handbook](../MODULES.md)

Choose the workflow based on what animates. Use UI tweens for transitions, sprite clips for frame sequences, and skeletal clips and state machines for 3D characters.

## Slide and fade a UI panel

After creating the host and its nodes, select the host and start both transitions. Timing here is in milliseconds. The UI frame loop advances the tweens.

```squirrel
ui.select("hud");
ui.animateHostPos(40, 80, 350, "outQuad");
ui.animateItemOpacity("panel", 1.0, 250, "outCubic");
```

Start a transition in response to a change in state. Calling it each frame restarts it repeatedly.

## Animate a character

For 2D frame animation, describe the frames and frame timing in a clip, advance playback in the update loop, then render the active frame. Keep rotated atlas frame metadata with the clip so playback can reconstruct the intended orientation.

For a skeletal character, load the model and compatible clips, select an initial state, and advance the state machine before rendering. Decide which system owns root movement when combining animation with character movement. Process animation notifications in the game update so gameplay events follow the same clock as playback.

See the [full animation guide in Chinese](../../../usr/modules/animation.md) for clip setup, import, motion matching, root motion, and notifications.
