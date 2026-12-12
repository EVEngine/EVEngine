"""Offline provenance and glTF dependency validation; no third-party packages."""
from pathlib import Path
import hashlib
import json
import struct

root = Path(__file__).resolve().parent / "assets" / "quaternius"


def require(condition, detail):
    if not condition:
        raise RuntimeError(detail)


manifest = json.loads((root / "sha256.json").read_text(encoding="utf-8"))
for name, expected in manifest.items():
    require(hashlib.sha256((root / name).read_bytes()).hexdigest() == expected, f"Hash mismatch: {name}")
for path in root.glob("*.gltf"):
    doc = json.loads(path.read_text(encoding="utf-8"))
    require(doc["skins"] and doc["meshes"], f"Missing skin or mesh: {path.name}")
    for ref in doc.get("buffers", []) + doc.get("images", []):
        require((root / ref["uri"]).is_file(), f"Missing asset: {ref['uri']}")
    require(len(doc["skins"][0]["joints"]) == 65, f"Wrong joint count: {path.name}")
blob = (root / "AnimationLibrary.glb").read_bytes()
require(blob[:4] == b"glTF", "AnimationLibrary.glb is missing its GLB signature")
size = struct.unpack_from("<I", blob, 12)[0]
doc = json.loads(blob[20:20 + size])
required = {"Idle_Loop", "Walk_Loop", "Jog_Fwd_Loop", "Sprint_Loop",
            "Crouch_Fwd_Loop", "Dance_Loop", "Punch_Jab", "Sword_Attack"}
missing_actions = required - {a["name"] for a in doc["animations"]}
require(not missing_actions, f"Missing actions: {sorted(missing_actions)}")
require(len(doc["skins"][0]["joints"]) == 53, "Unexpected skeleton joint count: AnimationLibrary.glb")
print(f"PASS: {len(manifest)} hashes, both character dependency closures, eight required actions")
