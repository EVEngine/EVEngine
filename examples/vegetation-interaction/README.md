# Scene vegetation interaction

Run `make run/win32-debug GAME=examples/vegetation-interaction` (Linux: `linux-debug`).

The scene uses the native `VegetationRuntime` for one shared wind, radial character
interaction and damped recovery. Geometry is a reproducible synthetic fixture:
segmented grass/shrub ribbons and stylized trees with authored root, branch and
leaf weights, not imported production vegetation.
The example selects the existing Forward+ lighting path on both backends.

- WASD: move the orange character; Space: toggle automatic walking.
- F: toggle wind; I: toggle character interaction.
- The initial automatic walk makes smoke runs exercise contact and recovery.

Trees demonstrate visual bending only. This fixture does not add a physical trunk
collider; games should keep their existing trunk/character physics collision.

The script submits movement, advances simulation, prepares materials, then draws.
Hot reload releases the previous runtime before rebuilding scene registrations.
Runtime/texture ownership and the imported-manager adapter are documented in
`docs/dev/vegetation-runtime.md`.
