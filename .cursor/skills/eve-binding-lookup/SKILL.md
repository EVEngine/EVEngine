---
name: eve-binding-lookup
description: Find callable EveScript signatures in the installed build and check scripts after choosing a binding.
---

# eve-binding-lookup

Start with a small MCP search, for example `eve_api_search` with `{"query":"save frame","projection":"summary-v1","limit":5}`. Exact module and class filters narrow results when you know their installed names.

On a miss, inspect the separate suggestions. A suggested key can describe a different operation. Compare its signature with the intended behavior, then fetch the chosen key with `eve_api_get`, for example `{"key":"gfx/saveFramePng"}`. If no signature fits, search the object or operation separately. For offline lookup, filter the installed `share/eve/ai/eve-api.json` by key and inspect just the matching contracts.

From the game directory, set `SDK` to the installed SDK root and check the scripts you changed together:

```sh
python3 "$SDK/share/eve/ai/check_scripts.py" main.nut config.nut
```

Use the reported file, location and fix to correct the batch of errors. To verify visible behavior, exercise the changed path in the running game.
