#!/usr/bin/env python3
"""Bake SCAD mechanical parts to OBJ (and optionally native .eva via eve asset import).

Always regenerates the authoritative SCAD/rig/OBJ sources from design.py first.
When OpenSCAD is available, each part is also compiled with -D part="..." to verify
the SCAD modules match the committed OBJ batches.
"""
from __future__ import annotations

import argparse
import shutil
import subprocess
import sys
import tempfile
import uuid
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
REPO = ROOT.parents[1]
sys.path.insert(0, str(REPO / "scripts"))
import utf8_stdio  # noqa: E402
from scad_mesh import read_vertices, write_obj  # noqa: E402

PARTS = ("pedestal", "slew", "shoulder", "elbow", "wrist", "tool")


def bake_openscad(openscad: str, parts):
    source = ROOT / "assets" / "mechanism.scad"
    with tempfile.TemporaryDirectory() as tmp:
        for part in parts:
            stl = Path(tmp) / f"{part}.stl"
            subprocess.run(
                [
                    openscad,
                    "--hardwarnings",
                    "--export-format",
                    "asciistl",
                    "-D",
                    f'part="{part}"',
                    "-o",
                    str(stl),
                    str(source),
                ],
                check=True,
                timeout=240,
            )
            vertices = read_vertices(stl)
            write_obj(ROOT / "assets" / f"{part}.obj", vertices, "mechanism.scad")
            print(f"{part}: {len(vertices) // 3} triangles (OpenSCAD)", flush=True)


def bake_eva(eve: str, openscad: str):
    # mechanism.rig.json beside mechanism.scad selects multi-part import automatically.
    source = ROOT / "assets" / "mechanism.scad"
    package = str(uuid.uuid5(uuid.NAMESPACE_URL, "evengine:scad-mechanical:mechanism"))
    eva = ROOT / "assets" / "mechanism.eva"
    subprocess.run(
        [
            eve,
            "asset",
            "import",
            str(source),
            "--from",
            "scad",
            "--openscad",
            openscad,
            "--out",
            str(eva),
            "--package-id",
            package,
            "--name",
            "mechanical.boom",
        ],
        check=True,
    )
    subprocess.run([eve, "asset", "validate", str(eva)], check=True)
    print(f"wrote {eva}", flush=True)


def main(argv: list[str] | None = None) -> int:
    utf8_stdio.enable_utf8_stdio()
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--openscad", default=shutil.which("openscad"))
    parser.add_argument("--part", choices=PARTS, action="append")
    parser.add_argument("--eve", help="Also import multi-part .eva with ScadRig")
    parser.add_argument(
        "--from-design-only",
        action="store_true",
        help="Skip OpenSCAD verification and keep design.py OBJ emitters",
    )
    args = parser.parse_args(argv)
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    import design  # noqa: WPS433

    if (not args.from_design_only or args.eve) and not args.openscad:
        parser.error("Install OpenSCAD or pass --openscad / --from-design-only; --eve requires OpenSCAD")
    design.main()
    parts = tuple(args.part) if args.part else PARTS
    if not args.from_design_only:
        bake_openscad(str(Path(args.openscad).resolve()), parts)
    if args.eve:
        bake_eva(str(Path(args.eve).resolve()), str(Path(args.openscad).resolve()))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
