# Validation and iteration record

Validated on Windows with the installed desktop SDK at
`C:/Users/xiaofans/Workspace/eve-sdk/win32/bin/eve.exe`.

- Repository example layout check: passed (246 examples in the development worktree).
- Project smoke harness: passed, six-second live window, minimum two seconds,
  first present observed and no error markers.
- `make check` against `origin/dev`: passed in the isolated development worktree.
- `python -m ruff check examples/afterstorm/verify_play.py`: passed.
- Full legal-action playthrough: passed after final presentation changes. Three
  repairs, both optional mail pickups, departure and completion; full restart
  returned to a fresh title state. Native evidence session completed successfully.
- Asset processing: strict QC passed for all six processed sheets/props. Hero
  body-scale coefficient of variation 0.0266; no clipped, empty or clamped frames.
- Engine readback inspected for title, bridge crossing, repaired workshop and
  completion. Screenshot artifacts and request/observation receipts are adjacent.

The verifier's simulated duration is a test measurement, not a claim of human
playtime. The game is a short adventure slice; it has not had external playtesting.
No hosted CI, PR integration, cross-platform runtime run or full engine rebuild
was performed. No engine source changes were required.

## Iteration findings

1. The first configuration mistakenly requested `image` and `inventory` root
   slots. Inventory is explicitly instantiated with `eve.Inventory()`; image
   loading uses `gfx.loadTexture`. Fixed the example, not the engine.
2. An exported helper was referenced as a local function inside its module;
   converted it to a local closure and reran the real frame path.
3. SDL input injection receipts did not cause `Keyboard.isDown` to change in the
   installed SDK. Gameplay verification therefore uses the declared Play actions.
   Separate desktop keyboard validation was attempted, but the Computer Use
   runtime returned expired-continuation/kernel errors. Physical keyboard input
   is not claimed as verified. The input mappings use existing Keyboard APIs.
4. The first verifier route tried to walk through the solid generator body.
   Changed the route to approach the open service side; retained the collision.
5. Frame stepping uses the host clock, so movement arrival assertions allow a
   14-pixel tolerance rather than assuming each host frame advances exactly 1/60s.
6. Visual review found the initial bridge drawing below its crossing plane and
   an interaction label obscuring the character. Corrected the bridge offset,
   used the sprite processor's foot anchor, moved prompts to the HUD, and rendered
   large titles with a 48px font atlas. Repeated the entire playthrough afterward.

The implementation was performed by one agent after concept approval. No manual
art editing or gameplay-state intervention was used. Multi-agent integration is
a separate roadmap item. Development wall-clock duration was not instrumented;
no duration estimate is presented as a measured baseline.

## Generator service-point regression

The macOS desktop SDK ran both routes with the interaction center at (695, 395).
Each route walks toward (695, 445), observes `near == "generator"` before
interaction, tunes and powers the machine, makes all three repairs, departs and
restarts. On the original scene the same walk observed an empty `near` value.

The archived [two-letter receipt](service-point/two-mail.json.gz) and
[zero-letter receipt](service-point/zero-mail.json.gz) contain the Play requests,
responses and session criteria as gzip-compressed JSON. Each archive normalizes
the host's absolute gameRoot to the example's repository-relative path.
Screenshot entries record the run-local capture paths and readback responses.

The independent verifier worktree was created at 17:26 UTC on 2026-12-28.
Integration found an integer coordinate reaching a float-only sensing binding.
After the scene fix, both routes passed. Receipt review also exposed a
structured readback warm-up error. The verifier now advances frames and retries
that response, and both routes were repeated to archive seven successful
captures each. The final route finished at 17:33 UTC, about seven minutes
after worktree creation. No manual gameplay intervention was used.
