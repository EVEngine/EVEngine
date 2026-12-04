# PixelWorld Physics

`pixelworld_physics` is an optional L5 composition module. It converts an owning
`PixelFragment` detached by PixelWorld into one Box2D dynamic body without making
Physics a second source of live terrain.

The 2D runtime profile exposes the module as `pixelworldPhysics`. Scripts create an
owned projection with `pixelworldPhysics.newTerrainCache()`, then call
`cache.sync(physicsWorld, pixelWorld, maximumFixturesPerChunk)` after authoritative
PixelWorld edits or steps. The shipped `examples/pixelworld` game exercises this
production path; the cache is a projection and never becomes the material authority.
`cache.clear(physicsWorld)` removes every projected body from that same live physics
world. `cache.getSourceRevision()` reports the authoritative PixelWorld revision
represented by the cache, while `cache.getBodyCount()` reports the current number of
projected static bodies; both accessors return zero for an empty cache.

`PixelFragmentBody::create()` performs deterministic top-left greedy rectangle
decomposition, creating one fixture per maximal rectangle under an explicit fixture
budget. The adapter retains the detached bitmap and a generation-qualified
`PhysicsLink`; it never retains `World*` or `Body*` across calls.

`settleIfSleeping()` resolves the link, leaves awake bodies unchanged, and snaps a
sleeping bitmap to the nearest quarter turn. It first asks PixelWorld to rasterize the
entire bitmap transactionally and destroys the physics body only after that succeeds.
Occupied terrain, stale PixelWorld epochs, or stale physics handles therefore leave
the body/bitmap ownership intact. `releasePhysics()` explicitly destroys a live body
without returning its bitmap to terrain.

`PixelTerrainCollisionCache` is the static projection. `sync()` consumes only owning
dirty-Chunk snapshots newer than its represented revision and stages every replacement
body before changing the live cache. Static terrain uses deterministic binary boundary
contours with collinear simplification and Box2D chain/loop fixtures, rather than filled
per-pixel rectangles. Extraction samples a one-cell authoritative neighbor halo, suppresses
internal Chunk seams, and rebuilds an already-projected cardinal neighbor when a dirty border
can invalidate its contour. Every Chunk has explicit contour/vertex budgets. A failed candidate
destroys all staged bodies and preserves existing cache entries; PixelWorld restore, Catalog
epoch change, or a different Physics world forces a full rebuild without dereferencing stale
pointers.

Character controllers can call `probeTerrainCircle()` for current penetration/material contact
and `sweepTerrainCircle()` for continuous movement. Both query PixelWorld directly, ignore
non-solid materials, enforce candidate-cell budgets and use deterministic cell tie-breaking.
Sweep tests straight faces and rounded cell corners, so diagonal corner motion does not inherit
the false positives of a merely expanded AABB. These queries return owning value receipts and
retain no PixelWorld or Physics pointer across calls.

## Scripted collapse

Instantiate `eve.PixelFragmentSession()` after loading `pixelworldPhysics`.
Call `detach(physicsWorld, pixelWorld, minX, minY, maxX, maxY, supportY)` after
terrain edits. It returns a standard Result whose value counts newly created
bodies. Bounds are inclusive, each side is limited to 128 cells, and components
smaller than four cells remain terrain. The session caps active debris
at 32 bodies and 4096 solid cells. Components outside its budget or rejected by
Box2D are put back in their original terrain cells.

Update the terrain cache before advancing Box2D and call
`settle(physicsWorld, pixelWorld)` afterward. Its Result value reports the
number of bodies rasterized. Occupied target cells leave the fragment active
for a later attempt. `renderCells(physicsWorld)` returns flat world-space
`[x, y, materialId, ...]` triples. Each call scans the active fragment bitmaps
and allocates an owning script array.

Use the session on the simulation thread with the same world pair while
fragments are active. Its bitmaps belong to the session and its bodies belong
to the Physics world. Call `clear(physicsWorld)` and check the Result before
resetting the experiment or releasing the session while its Physics world is
live. The Physics world destroys its owned bodies on teardown.
