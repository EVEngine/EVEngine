"""Repair GLB core material flags from an Unreal/glTF parity report."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import tempfile
from pathlib import Path

from glb_io import encode_glb, read_glb


def _read_glb(path: Path) -> tuple[dict, bytes]:
    return read_glb(path)


def _write_glb(path: Path, document: dict, remaining_chunks: bytes) -> None:
    encoded = encode_glb(document, remaining_chunks)
    output = tempfile.NamedTemporaryFile(dir=path.parent, prefix=path.name + ".", delete=False)
    temporary = Path(output.name)
    try:
        with output:
            output.write(encoded)
        os.replace(temporary, path)
    finally:
        temporary.unlink(missing_ok=True)


def repair(report: dict, manifest: dict, asset_root: Path) -> int:
    asset_root = asset_root.resolve()
    expected = {}
    for row in report["materials"]:
        expected[(row["outputFile"], row["exportedMaterial"])] = row
    pending = []
    for artifact in manifest["artifacts"]:
        relative = artifact.get("path")
        if not relative or artifact.get("assetClass") != "StaticMesh":
            continue
        path = (asset_root / relative).resolve()
        if not path.is_relative_to(asset_root):
            raise ValueError(f"artifact escapes asset directory: {relative}")
        document, chunks = _read_glb(path)
        dirty = False
        for material in document.get("materials", []):
            row = expected.get((relative, material.get("name", "")))
            if not row:
                continue
            alpha = row["alphaMode"]["ueExpected"]
            if material.get("alphaMode", "OPAQUE") != alpha:
                material["alphaMode"] = alpha
                dirty = True
            if alpha == "MASK":
                cutoff = row["alphaCutoff"]["ue"]
                if abs(float(material.get("alphaCutoff", 0.5)) - cutoff) >= 1e-9:
                    material["alphaCutoff"] = cutoff
                    dirty = True
            elif "alphaCutoff" in material:
                del material["alphaCutoff"]
                dirty = True
            double_sided = row["doubleSided"]["ue"]
            if bool(material.get("doubleSided", False)) != double_sided:
                if double_sided:
                    material["doubleSided"] = True
                else:
                    material.pop("doubleSided", None)
                dirty = True
        if dirty:
            pending.append((path, document, chunks, artifact))
    for path, document, chunks, artifact in pending:
        _write_glb(path, document, chunks)
        artifact["bytes"] = path.stat().st_size
        artifact["sha256"] = hashlib.sha256(path.read_bytes()).hexdigest()
    return len(pending)


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--report", type=Path, required=True)
    parser.add_argument("--manifest", type=Path, required=True)
    args = parser.parse_args()
    report = json.loads(args.report.read_text(encoding="utf-8"))
    manifest = json.loads(args.manifest.read_text(encoding="utf-8"))
    changed = repair(report, manifest, args.manifest.parent)
    args.manifest.write_text(json.dumps(manifest, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print(f"repairedGlbFiles={changed}")


if __name__ == "__main__":
    import sys

    sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
    from scripts import utf8_stdio

    utf8_stdio.enable_utf8_stdio()
    main()
