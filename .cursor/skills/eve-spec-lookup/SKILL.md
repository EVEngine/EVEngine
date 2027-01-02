---
name: eve-spec-lookup
description: Locate one requirement, entity or tuning value in a benchmark JSON specification by section or declared ID.
---

# eve-spec-lookup

Set `SDK` to the installed SDK root. When implementing or independently checking a criterion, index the supplied spec once:

```sh
python3 "$SDK/share/eve/ai/spec_index.py" ARPG-01.spec.json
python3 "$SDK/share/eve/ai/spec_index.py" ARPG-01.spec.json /simulation/step_hz
```

The index contains top-level section names and a map from JSON pointers to declared IDs. For an ID such as `B1`, find its value in that map and pass the corresponding pointer as the second argument. If multiple paths share an ID, choose the surrounding section relevant to the requirement.

Read neighboring fields when units, conditions or thresholds depend on them. Use the retrieved specification and its accompanying evaluation criteria to decide acceptance. Keep the pointer with the check so a later reviewer can revisit the same requirement.
