# Animation Retarget Editor

Run `eve run` from this directory with an engine build that includes the animation editor.
The viewport compares the same clip time on two procedural leg skeletons with different segment lengths.
Drag **Time** to scrub both poses. Edit the FK, IK, stride and planting settings, then click
**Apply chain settings** to rebuild the candidate. The contact report compares the RMS error
before and after IK in target pose units. **Bake clip** replaces an independent animation
clip and switches the target viewport to its playback.

Set `EVE_IK_RETARGET_PROOF=1` when running the example to rebuild the candidate,
bake it, compare the sampled pose and capture the comparison with the engine renderer.
