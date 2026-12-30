---
name: eve-input-receipt
description: Check one ordinary input on an already running EVEngine game, or resume a pending batch without reinjecting it.
---

# eve-input-receipt

Confirm the running game's `eve_status.gameRoot` and local MCP port. Set `SDK` to the installed SDK root and `PORT` to that port. Pass a single batch object on stdin. For a capture, use a fresh path writable by the game. For example, to test a project exposing a button mask through the observation `buttons`:

```sh
python3 "$SDK/share/eve/ai/input_receipt.py" --port "$PORT" --batch - <<'JSON'
{"actions":[{"op":"mouse_button","button":"right","down":true}],"observation":"buttons","expect":{"held":2},"waitFrames":4,"capture":true,"capturePath":"right-down.png"}
JSON
```

Adapt the field and expected value to the actual game. Release the held button after inspection with a second batch containing `{"actions":[{"op":"mouse_button","button":"right","down":false}]}`. For a click, place down, inline wait and up in one batch and observe the resulting game action.

If a submission already returned a pending ID, run `python3 "$SDK/share/eve/ai/input_receipt.py" --port "$PORT" --id "$ID"`. The client polls locally. Read injected count, before/after, gameplayResponse and the two frame IDs together. `alreadyMatched` means the expected value held before the input. A timeout with a known ID can be investigated by that ID; resubmitting an attack or purchase could apply it twice.
