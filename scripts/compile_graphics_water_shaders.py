#!/usr/bin/env python3
"""Compile the water mesh-shader fragment to a SPIR-V C++ include array."""

from __future__ import annotations

import subprocess
from pathlib import Path
import utf8_stdio
from spirv_embed import spv_to_inc

ROOT = Path(__file__).resolve().parents[1]
SHADER_DIR = ROOT / "src" / "modules" / "graphics" / "shaders"

SHADERS = [("water.vert", "vert"), ("water.frag", "frag")]




def main() -> int:
    for name, stage in SHADERS:
        src = SHADER_DIR / name
        if not src.is_file():
            raise SystemExit(f"missing {src}")
        out_spv = src.with_suffix(".spv")
        r = subprocess.run(["glslc", f"-fshader-stage={stage}", str(src), "-o", str(out_spv)],
                           capture_output=True, text=True)
        if r.returncode != 0:
            raise SystemExit(f"glslc failed for {name}:\n{r.stderr or r.stdout}")
        array = f"{src.stem}_{stage}_spv"
        spv_to_inc(out_spv, array, SHADER_DIR / f"{src.stem}_{stage}_spv.inc")
    return 0


if __name__ == "__main__":
    utf8_stdio.enable_utf8_stdio()
    raise SystemExit(main())
