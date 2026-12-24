#!/usr/bin/env python3
"""Compile voxel_rect GLSL to SPIR-V C++ include arrays (uses glslangValidator)."""

from __future__ import annotations

import subprocess
import sys
import shutil
from pathlib import Path
import utf8_stdio
from spirv_embed import spv_to_inc

ROOT = Path(__file__).resolve().parents[1]
SHADER_DIR = ROOT / "src" / "modules" / "graphics" / "shaders"

SHADERS = [
    ("voxel_rect.vert", "vert"),
    ("voxel_rect.frag", "frag"),
]




def compile_shader(src: Path, stage: str) -> Path:
    out = src.with_suffix(".spv")
    # Prefer glslc, fall back to glslangValidator.
    if shutil.which("glslc"):
        cmd = ["glslc", f"-fshader-stage={stage}", str(src), "-o", str(out)]
    else:
        cmd = ["glslangValidator", "-V", str(src), "-o", str(out)]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode != 0:
        raise SystemExit(f"compile failed for {src.name}:\n{r.stderr or r.stdout}")
    return out


def main() -> int:
    if not SHADER_DIR.is_dir():
        raise SystemExit(f"missing shader dir: {SHADER_DIR}")
    for name, stage in SHADERS:
        src = SHADER_DIR / name
        if not src.is_file():
            raise SystemExit(f"missing {src}")
        spv = compile_shader(src, stage)
        stem = src.stem  # voxel_rect
        array = f"{stem}_{stage}_spv"
        spv_to_inc(spv, array, SHADER_DIR / f"{stem}_{stage}_spv.inc")
        spv.unlink(missing_ok=True)
    return 0


if __name__ == "__main__":
    utf8_stdio.enable_utf8_stdio()
    sys.exit(main())
