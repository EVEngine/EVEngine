---
name: eve-verify-game
description: Run fresh-game acceptance checks and collect same-frame gameplay evidence with the installed SDK.
---

# eve-verify-game

Use this when delivery needs reproducible evidence from a new game process. Set `SDK` to the installed SDK root. From the project directory, save an ordered JSON array as `plan.json`. This example applies to Ember Gate on the title screen:

```json
[
  {
    "actions": [
      {"op":"key","key":"Return","down":true},
      {"op":"wait","frames":2},
      {"op":"key","key":"Return","down":false}
    ],
    "observation":"state",
    "expect":{"state":"playing"},
    "waitFrames":30
  }
]
```

Choose an observation declared by the project and a field that changes as a result of the input. Set the trailing wait to cover the game's observation publication interval. The inline wait controls how long the key is held.

```sh
python3 "$SDK/share/eve/ai/verify_game.py" . plan.json --out evidence
```

Run with a Python environment containing Pillow. Each screenshot is decoded and checked against the dimensions in its receipt. The default `expectMode` is `change`. To check fields at both ends of a batch (for example a paused simulation tick), use `"expectMode":"sameEndpoints"` with their expected values. This comparison samples the two endpoints; continuous invariants need intermediate observations.

The runner chooses a local port, checks the game root, supplies fresh capture paths and stops its own process. Read the returned manifest. Each passing step links its receipt and PNG with a shared frame ID. A failed step stops the sequence; inspect that receipt before changing the plan. If startup fails, use phase, exitCode and firstDiagnostic when available, then the indexed engine log. For delivery, count the manifest's passing steps and link the artifacts relative to the manifest directory.

For video delivery from existing frame lists, put each window in an export plan, e.g.
`[{"id":"boss","args":["-f","concat","-safe","0","-i","boss.ffconcat","-an","-fps_mode","vfr"],"output":"boss.mp4"}]`.
Run `python3 "$SDK/share/eve/ai/export_evidence.py" clips.json` with ffmpeg on PATH. Paths are relative to the plan; give each step one output. Inspect the exit status directly before reading logs in a separate command. On failure the JSON identifies the window, diagnostic, log and preceding completed outputs. Correct the failed window and append `--step boss` to retry it; then export any pending windows. Check the finished clip against the requested duration and source event.
