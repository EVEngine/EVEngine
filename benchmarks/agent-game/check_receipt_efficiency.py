"""Replay ARPG search misses and verify compact evidence on a running SDK candidate."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile

from check_installed_starters import runtime

ROOT = Path(__file__).resolve().parents[2]
MISSES = [
    ("drawCube", "", ""), ("newCamera", "", ""), ("newRenderable", "", ""),
    ("graphics", "", "Graphics"), ("create", "scene", ""), ("saveScreenshot", "", ""),
    ("File.write", "", ""), ("destroyCamera", "", ""), ("bias", "gfx", ""),
]


def check(exe, project, port, sdk):
    ai = sdk / "share/eve/ai"
    spec = project / "ARPG-01.spec.json"
    index = json.loads(subprocess.check_output([sys.executable, ai / "spec_index.py", spec]))
    pointer = next(path for path, ident in index["ids"].items() if ident == "B1")
    boss = json.loads(subprocess.check_output([sys.executable, ai / "spec_index.py", spec, pointer]))
    assert boss["id"] == "B1"
    with tempfile.TemporaryDirectory() as directory:
        out = Path(directory)
        with runtime(exe, project, out / "engine.log", port, reconnect=True) as call:
            for query, module, cls in MISSES:
                reply = call("eve_api_search", {"query": query, "module": module, "class": cls,
                                                 "projection": "summary-v1"})
                assert not reply["matches"] and 0 < len(reply["suggestions"]) <= 3, reply
                for item in reply["suggestions"]:
                    details = call("eve_api_get", {"key": item["key"]})
                    assert details["ok"] and item["signature"], item
                print(query, [item["key"] for item in reply["suggestions"]])
            text = "state " + "状态" * 300
            cursor = call("eve_console_read", {})["cursor"]
            for message in (text, "distinct", text):
                call("eve_console_write", {"level": "info", "text": message})
            args = {"sinceSeq": cursor, "level": "info"}
            compact = call("eve_console_read", args)
            raw = call("eve_console_read", dict(args, raw=True))
            group = next(line for line in compact["lines"] if line.get("textBytes") == len(text.encode()))
            assert group["occurrences"] == 2 and group["lastSeq"] > group["seq"]
            assert len(group["text"].encode()) <= 512
            assert [line["text"] for line in raw["lines"]].count(text) == 2
            assert compact["cursor"] == raw["cursor"]
            print("console bytes (compact/raw)", *(len(json.dumps(r, ensure_ascii=False).encode()) for r in (compact, raw)))
            capture = out / "start.png"
            batch = {"actions": [{"op": "key", "key": "Return", "down": True}, {"op": "wait", "frames": 2},
                                 {"op": "key", "key": "Return", "down": False}],
                     "waitFrames": 30, "observation": "state", "expect": {"state": "playing"},
                     "capture": True, "capturePath": str(capture)}
            line = subprocess.check_output([sys.executable, ai / "input_receipt.py", "--port", str(port),
                                            "--batch", "-"], input=json.dumps(batch), text=True)
            result = json.loads(line)
            assert result["before"]["state"] == "title" and result["after"]["state"] == "playing", result
            assert result["injected"] == 2 and result["frameId"] == result["stateFrameId"] > 0
            assert result["captured"] and capture.read_bytes().startswith(b"\x89PNG")
            print("input", result["gameplayResponse"], result["frameId"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path)
    parser.add_argument("project", type=Path)
    parser.add_argument("--port", type=int, default=19534)
    args = parser.parse_args()
    check(args.sdk.resolve() / "bin/eve", args.project.resolve(), args.port, args.sdk.resolve())
