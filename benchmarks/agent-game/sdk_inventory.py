"""Print comparable file fingerprints from an installed desktop SDK."""

import argparse
import hashlib
import json
from pathlib import Path
import subprocess


def inventory(root: Path) -> dict:
    root = root.resolve(strict=True)
    binaries = [root / "bin" / name for name in ("eve", "eve.exe", "eve.app/Contents/MacOS/eve")]
    binary, = [path for path in binaries if path.is_file()]
    ai = root / "share/eve/ai"
    catalog = ai / "eve-api.json"
    contracts = json.loads(catalog.read_text(encoding="utf-8"))
    if contracts["count"] != len(contracts["contracts"]):
        raise ValueError("Binding Contract count differs from its declared count")
    examples = root / "share/eve/examples"
    if not (examples / "basic/main.nut").is_file():
        raise ValueError("installed SDK is missing examples/basic/main.nut")
    files = [binary, catalog, ai / "eve-api.d.ts", ai / "SKILL.md", root / "llms.txt"]
    for directory in (examples, root / ".cursor/skills", root / "share/eve/fonts"):
        files.extend(path for path in directory.rglob("*") if path.is_file())
    result = subprocess.run(
        [str(binary), "--version"], cwd=root, capture_output=True, check=True, encoding="utf-8"
    )
    return {
        "schema": "evengine.agent-game.sdk-inventory",
        "version": 1,
        "engine": result.stdout.strip(),
        "contractCount": contracts["count"],
        "sha256": {
            path.relative_to(root).as_posix(): hashlib.sha256(path.read_bytes()).hexdigest()
            for path in sorted(files)
        },
    }


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path)
    print(json.dumps(inventory(parser.parse_args().sdk), indent=2, ensure_ascii=False))
