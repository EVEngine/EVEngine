# Scene vegetation wind and interaction

`graphics::VegetationRuntime` is a scene-owned coordinator in the existing graphics
module. `Graphics.newVegetationRuntime()` returns a script-owned instance. There
is no process-wide simulation singleton. The process counter only qualifies
non-persistent handle identities across runtime destruction and recreation.

## Frame contract

1. Finish character movement/physics and copy each capsule into `updateInteractor`.
2. Call `advance(dt)` once per simulation step, including frames without rendering.
3. Call `prepareFrame(factory, surface)` before any draw or capture. Prepare other
   materials with the same runtime; an already prepared revision only binds state.
4. Draw rest geometry using either the native PBR fields or the CPU
   `deformVegetation(runtime.field(), ...)` path, never both on the same mesh.

All mutations and GPU calls run synchronously on the graphics owner thread;
there are no callbacks, locks, deferred actor pointers, ECS structural mutations,
events, service lookup, or new tool protocol. Immutable CPU sampling may run on
workers only while the owner is not mutating. No new ECS System is introduced.

## Wind ownership

`setWind(direction, strength)` selects manual control. `setWeatherWind(speed,
degrees)` selects a copied weather input: 0 degrees points +Z, 90 degrees points
-X, and strength is `clamp(speed / 12 m/s, 0, 1.2)`. A scene using weather calls
this after updating its Weather instance; a scene without weather simply uses
manual wind. No weather object is retained or required by graphics.

The existing Pcg smoothing/phase rules drive one `VegetationWindState`. TreeWind
and GrassWind consumers use `wind()` and `time()` with their existing apply
functions; the native PBR/TVE path samples the same runtime's field and time.
The two legacy shader families provide shared wind, while character interaction
uses the PBR/TVE field path. This change does not add interaction to legacy
custom tree/grass shaders or move fog wind ownership.

## Interaction projection and recovery

Capsule position is its bottom; height includes both hemispheres and must be at
least twice its radius. Velocity is supplied in m/s and contributes a bounded
directional drag. Layer bits select 0..8. At most 64 copied sources are active.
Slots are visited in stable order and handles combine runtime identity with
`RuntimeHandle` index/generation; generation exhaustion retires the slot.

The default grid is 64x64 over 16x16 metres. `configure` selects fixed X/Z bounds
and the Y plane at which capsules affect plant roots. This is a ground-vegetation
interaction slice, not a full 3D force volume: CPU sampling and GPU root/pivot
sampling both use the same slice regardless of vertex height. Multi-level terrain
should use separate scene runtimes/slices. The bounds do not follow the camera.

Within a capsule's slice, smooth radial falloff points away from the character;
at the exact center there is no arbitrary radial direction. Multiple source
vectors sum and clamp to unit length. A per-texel analytic underdamped spring
(18 rad/s, damping ratio .72) follows this target; displacement is bounded and
small settled residuals snap to zero. Signed displacement permits light rebound.
The legacy Motion alpha's fourth-power response is inverted when encoding the
response, preserving the authored deformation evaluator. Static interaction is
combined as a bounded vector instead of replacing imported Element semantics.

Moving/teleporting a source changes its target position without sweeping a path.
Previously affected cells recover independently. Withdrawal invalidates the
handle immediately and leaves only this transient recovery. Actor destruction
withdraws its source; destroying the runtime invalidates every source. Hot reload
rebuilds registrations from current actors. No addresses or handles are saved.

`advance` accepts finite dt in [0,1] seconds; callers subdivide longer pauses
without dropping simulation time. Time and all inputs are explicit; no RNG or
wall clock is used. Identical ordered inputs are repeatable on the same backend.
CPU/GPU half-float fields and transcendental functions have numerical tolerance,
not bit-exact replay parity. The supplied scene uses synthetic weighted ribbons.

## Static/imported state

The runtime's `VegetationField` is the single field authority. `restoreField`
atomically replaces ordinary asset definitions; `replaceBakedFields` atomically
admits a native nine-layer manager projection. `syncVegetationInteractions` in
asset/graphics bakes existing imported TVE Elements and converts their Motion
encoding before admission. Call it after manager/live-Element edits, not every
frame, then draw using the runtime's prepared surface. Imported manager motion
profiles are applied to source materials through the existing
`projectVegetationScene` projection before runtime preparation.

Authored scene documents remain their existing import authority; detached field
atlases are derived projections. No second mutable manager registry is introduced.
The existing `VegetationSceneInstance` remains compatible; hosts can obtain a
live-Element snapshot and feed its manager to this adapter. Preparing/drawing
both manager surfaces would apply deformation twice and is outside the contract.

The existing `eve.graphics.vegetation-field/1` format is unchanged. Its snapshots
contain authored globals/Elements, not transient imported atlas caches, response,
velocities, handles or GPU resources. Save/reload imported assets through their
existing scene-manager asset document and reconstruct the runtime.

## GPU publication and failure

First preparation uploads four nine-layer RGBA16F arrays plus a small repeat noise
texture. Wind and interaction updates compare packed Motion pixels and upload
one union rectangle across the nine layers; texture identities and the other
three channels are retained. Static asset changes prepare a complete replacement
set before publication. Equal prepared revisions perform no bake or upload.
Successful static replacement invalidates older surface texture borrows; prepare
every consuming material before starting any draw, including after import edits.

Invalid inputs, unsupported updates, allocation failures and rejected material
bindings preserve the previous published surface/revision. Simulation may be
ahead and preparation can be retried. Device loss follows the backend's ordinary
resource-loss contract; no GPU implementation can preserve lost resources.
The new array update checks facade ownership, format, bounds and pixel counts
before submission in both Vulkan and WebGPU. There is no silent backend fallback.

Factory ownership must outlive the runtime, release and consuming draws.
`release()` is checked and retryable; failed cleanup stays owned. Destruction
attempts release on the graphics thread; hosts should explicitly check release
before tearing down the factory. Texture facade ownership follows the existing
resource factory release contract. Reconfigure only after release.

## Architecture and validation

Applicable rules: Result/nodiscard and Doxygen lifetime contracts; short-root
composition via typed non-ECS handles; one authoritative field; injected time;
optional weather present/absent; shared backend contracts and failure preservation;
six-face module catalogue and explicit hot paths. No new persistence schema,
universal actor root, upward include, module or debt exemption is introduced.
No exception to the architecture rules is requested.

Tests are in `test/unit/graphics/graphics_pipeline_state_tests.cpp` and
`test/integration/graphics/vegetation_runtime_render_tests.cpp`; the example is
`examples/vegetation-interaction`. Source gate: `make check`. Host linkage must be
checked under SHARED and OBJECT; full platform suites run in CI. Weather-free
composition uses manual wind and does not instantiate a Weather provider. Claims
about L1/L2 trimming require a real reduced build, not the include graph alone.

## Local validation record (2026-11-13)

This Windows ARM64 host ran MSVC x64 Debug binaries under emulation; these are
not native ARM64 results. No architecture exception was taken.

### SDL ownership and screenshot fixes

The old native WebGPU dependency prefix contained only static `SDL2d.lib`.
Linking that archive into each engine DLL duplicated SDL's video state: a window
created through EVPlatform was rejected by EVBackends. Native desktop dependency
builds now produce both SDL forms with the system CRT. SHARED selects the import
library; OBJECT selects the static twin, retaining support for older static-only
WebGPU prefixes. Prebuilt SHARED prefixes without the matching SDL DLL/import
pair fail during configuration, rather than later while creating a window.
Three CMake contract tests cover missing runtimes, Debug/Release pairs and both
link routes. The original static-only prefix was preserved; SHARED validation
uses a separate `build/vegetation-shared-deps` prefix. Dependency inspection shows
EVFoundation, EVPlatform, EVBackends, ImGui and the host all import `SDL2d.dll`.

The first screenshot read the scene texture, while later screenshots read the
presented surface. The automatic fullscreen composite used vertically reversed
UVs; AO could initialize that same buffer through a second copy of the reversed
geometry. Both paths now use one top-origin vertex definition. A real-window
regression compares asymmetric scene coverage against three presented frames,
including AO-first initialization and subsequent AO disablement. Before the fix
it reported 14,180 mismatched pixels per frame; after the fix all 25 assertions
pass. This complements the PBR/ordinary mesh orientation regression.

### Passed checks

- All 12 focused cases passed separately under OBJECT and SHARED, without
  zeroerr warnings/failures. They include real native WebGPU publication,
  allocation reuse, failed publication/release, Squirrel ownership, contact and
  recovery, CPU/GPU coverage tolerance and presented viewport orientation.
  Evidence: `build/vegetation-test-results/summary.json` and
  `build/vegetation-shared-test-results/summary.json`.
- Both host routes linked. Final logs: `build/vegetation-object-link-final.log`,
  `build/vegetation-shared-final-build.log`,
  `build/vegetation-shared-test-build.log`. Own new SHARED sources also compiled
  with strict warnings. The complete existing WebGPU build uses the documented
  strict-warning opt-out because of existing unrelated warnings.
- The minimal SHARED composition has weather disabled, with keyboard, font and
  devtools enabled. Its real scene reached first present, accepted injected
  Space/F/I controls and completed wind/contact/recovery captures without an SDL
  assertion. Official smoke stayed alive for 38 seconds with no error markers:
  `build/vegetation-smoke-final.log`.
- `make check CI_BASE=HEAD` passed, including actual clang-format 18 execution,
  layering, binding coverage, architecture contracts, example structure,
  Result/nodiscard, quality metadata, profile matrix, lint and all 279 script
  tests. The task's existing HEAD is the explicit working-tree baseline; no
  catalogue baseline, allowlist or checker exemption was added. Authoritative
  log: `build/vegetation-check-verified.log`.
- Existing unrelated functional edits were retained. Necessary changed-line
  formatting in six unrelated files was compared against the pre-fix snapshot
  and confirmed whitespace-only. Snapshot: `build/vegetation-before-fixes/`.
  `git diff --check` passes.

### Visual evidence

The engine-owned screenshot API saved
`build/vegetation-fixed-{wind,wind-next,calm,contact,recovered}.png`. Both successive
wind frames and the later interaction stages were inspected; the viewport stays
upright across the switch to presented readback. The two wind frames show
movement in vegetation/character regions. Capture log:
`build/vegetation-scene-validation-final.log`; engine startup/control log:
`build/vegetation-shared-scene-fixed.log`. Test render artifacts are in
`build/vegetation-artifacts/webgpu/` and
`build/vegetation-shared-artifacts/webgpu/`. Validation processes were closed.

### Remaining platform limits

Vulkan's new upload translation unit compiled with strict warnings, but this
machine has no Vulkan SDK or x64 Vulkan driver (installed driver loaders are
ARM64/x86), and no configured WSL distribution. Full Vulkan linked/render parity
is not validated. Browser WebGPU array updates explicitly report Unsupported;
native WebGPU is the validated route. Full multi-platform suites remain for CI.
Engine soft restart is not claimed: scene-owned invalidation/re-registration is
covered, but that does not prove the engine reload service. No PR or CI run was
created as part of this local verification task.


## PR rebase (2026-12-03)

The delivery branch is based on current dev, retaining its WebGPU implementation
split and code-first architecture checks. Fullscreen geometry is shared by
Graphics.cpp and GraphicsPipelines.cpp; GBuffer retains its existing precomputed
projection, while forward PBR receives the ordinary-mesh Y conversion. The Nov 13
binary evidence above belongs to the original workspace, not a rebuilt dev head.
Current-head source verification is recorded in the PR. Full platform validation
remains for CI.
