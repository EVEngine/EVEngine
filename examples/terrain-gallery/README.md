# Terrain gallery

Renders three fixed terrain seeds under identical generation parameters, lighting, material,
camera, and chunk layout. The gallery is a visual regression aid for drainage morphology,
biome continuity, river-water width, and chunk seams.

```sh
make run/macosx-debug GAME=examples/terrain-gallery
```

Press 1 for the overview, 2 for the closeup, 3 for terrain-only geometry, and 4 for hydrology. Save captures explicitly with the engine screenshot tool to a chosen build-artifact path.
This example contains
procedural terrain and water only; the closeup is not Unity Terrain Detail
evidence. Terrain Detail validation requires an imported
`*.eve-details.json` sidecar and the instance-set/GPU resolver path.
