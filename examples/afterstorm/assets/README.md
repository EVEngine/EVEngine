# Asset provenance

All game artwork was generated for this example using the built-in ImageGen tool.
No external game's art or downloaded stock art is used. Prompts are saved beside
the runtime assets. The decorated reference was planning material only; the actual
game assembles the ground, props and animated actor separately.

- `ground.png`: foundation-only floating-island map; `base.prompt.txt`.
- `workshop.png`, `airship.png`, `bridge.png`, `generator.png`: independent prop
  generations, extracted with generate2dsprite strict QC, 512/256 pixel cells.
- `crate.png`, `planks.png`, `battery.png`, `lantern.png`: compact 2×2 prop sheet,
  extracted to 128 pixel transparent cells; `supplies.prompt.txt`.
- `hero/1.png` through `16.png`: four directions × four walk frames, 128 pixel
  transparent cells. Order: down, left, right, up. Shared scale and feet anchor;
  strict QC passed without empty, clipped or clamped frames.
- `audio/*.wav`: original deterministic synthesized wind/drone and short melodic
  feedback cues. Mono PCM16, 22050Hz. No samples from third-party recordings.
- `fonts/DejaVuSans-Bold.ttf`: reused from the repository's ember-guard example;
  the bundled `fonts/NOTICE.txt` retains its license notice.

Generation source IDs, prompts and processing QC are recorded in
`../evidence/asset-manifest.json` and `../evidence/asset-qc.json`.
Generated art is deliberately retained at modest runtime sizes; raw generation
files and processor scratch files are not required to run or package this game.
