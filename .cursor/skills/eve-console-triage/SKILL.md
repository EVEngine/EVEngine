---
name: eve-console-triage
description: Diagnose a running game from compact MCP console pages and recover the original log text for a specific sequence.
---

# eve-console-triage

Start with `eve_console_read` using `{"limit":30}`. Inspect distinct messages and levels. A repeated message carries its first `seq`, `occurrences` and `lastSeq`. A long ordinary message with `textBytes` has a preview; warnings and errors retain their text.

Keep the response's `cursor`. After reproducing the problem, request `{"sinceSeq":123,"limit":30}` with your saved cursor in place of 123. To retrieve the original text for sequence 180, use `{"sinceSeq":179,"limit":1,"raw":true}` and check the returned sequence. For the oldest line, remember that `sinceSeq:0` selects the newest page; adjust the raw page limit to reach it if still retained. A cursor older than `droppedThrough` indicates missing history.

Use the game's named observation for current gameplay state. Save raw log pages only when their original content matters. If the process has already exited, inspect the verification manifest's startup diagnostic and engine log.
