# Unity Terrain detail export

Copy `Editor/ExportEvEngineTerrainDetails.cs` into an `Editor` directory in the
source Unity project. Select the Terrain GameObject and run **Tools > EVEngine >
Export Selected Terrain Details**. Keep the default adjacent name
`<TerrainData path>.eve-details.json`; EVEngine discovers it automatically when
`--terrain` selects that TerrainData. A different location can be selected with
`eve asset import --from unity --terrain-details <project-relative path>`.

The exporter requires Unity 2022.2 or newer: its density, ground-alignment and
jitter fields are part of that version's [DetailPrototype API](https://docs.unity3d.com/2022.2/Documentation/ScriptReference/DetailPrototype.html).
It calls the public
`TerrainData.ComputeDetailInstanceTransforms` API for every prototype and patch,
so Unity remains authoritative for density, noise, random scale, ground alignment,
position jitter, and scatter-mode behavior. The sidecar stores canonical EVEngine
coordinates and schema `eve.unity-terrain-details/3`, including prototype
appearance and Terrain waving-grass globals. The importer validates the whole
file before adding any instances and continues to read schema versions 1 and 2.

Schema 3 identifies prototypes by their source asset GUID. Reusing the same
asset in multiple detail layers is rejected before exporting; distinct layer
identities require a coordinated exporter/importer schema change. Output is
written to a temporary sibling and replaced only after serialization succeeds.
