#!/usr/bin/env python3
"""Compile the waterfall mesh fragment GLSL to a SPIR-V C++ include array.

Source of truth: src/modules/graphics/shaders/waterfall_mesh.frag
Output:          src/modules/graphics/shaders/waterfall_mesh_frag_spv.inc
"""

from __future__ import annotations

import subprocess
import sys
from pathlib import Path
import utf8_stdio
from spirv_embed import spv_to_inc

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "src" / "modules" / "graphics" / "shaders" / "waterfall_mesh.frag"
OUT = ROOT / "src" / "modules" / "graphics" / "shaders" / "waterfall_mesh_frag_spv.inc"
ARRAY = "waterfall_mesh_frag_spv"




def main() -> int:
    if not SRC.is_file():
        raise SystemExit(f"missing {SRC}")
    spv = SRC.with_suffix(".spv")
    r = subprocess.run(["glslc", "-fshader-stage=frag", str(SRC), "-o", str(spv)],
                       capture_output=True, text=True)
    if r.returncode != 0:
        raise SystemExit(f"glslc failed for {SRC.name}:\n{r.stderr or r.stdout}")
    try:
        spv_to_inc(spv, ARRAY, OUT)
    finally:
        spv.unlink(missing_ok=True)
    return 0


if __name__ == "__main__":
    utf8_stdio.enable_utf8_stdio()
    sys.exit(main())
