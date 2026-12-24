# Signal station 3D

From this folder run `eve run --debug`. Hold Right until the beacon lights.
Hold Left to return home, or tap Return to reset immediately. A fresh process starts at home.

`main.nut` owns movement and display. `game.agent.json` exposes the read-only
`station` observation (normalized position and beacon state) and the same reset
used on returning home. Use `eve_play` capture after observing the transition.
Tap L to switch English and Chinese labels. Tap M to toggle reduced camera motion. The bundled font notice is in [NOTICE.txt](assets/fonts/NOTICE.txt).
