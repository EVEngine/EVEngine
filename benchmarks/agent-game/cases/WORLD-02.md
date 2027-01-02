# WORLD-02 terrain revision

Supply WORLD-02.spec.json and this revision to both engine arms. Use the WORLD-01
creation requirements and W01–W30 acceptance procedure with WORLD-02 as the
case identity. Apply the batch's preassigned execution order and budgets.
WORLD-02 owns its snapshot/save identifiers. Keep both original projects,
their manifests and WORLD-01 acceptance results under their old identities.

W02 tests actual land mesh vertices against the revised continuous height.
W07 measures the planted foot against the triangle directly beneath it. The
unchanged two-metre grid includes both corridor edges, and every land cell
uses the southwest-to-northeast diagonal. The four-metre transition reaches
the original outer height with continuous first derivative. River and bridge
rules retain priority. Collision and character support use the rendered
piecewise-planar surface. The standing-foot tolerance is 0.08 metres.

For independent evidence export the actual world-space upper land mesh as
triangle triples and planted foot positions from the isolated production
grounding path. Both use [x,y,z] metres. Exclude skirts, water and bridge meshes.
Sample both X signs at magnitudes 7.5, 8.5, 9.5, 10.5, 12.5 and 24.5, crossed
with Z values −19.25, 17.25, 37.75 and 53.5. Use schema
`world02.terrain-observation`, integer version 1, `land_triangles` and
`standing_feet`. Run `python3 benchmarks/agent-game/world_terrain.py observation.json`.
Keep the native movement, bank collision and bridge acceptance checks alongside
the isolated data. A synthetic mesh only exercises the verifier.
