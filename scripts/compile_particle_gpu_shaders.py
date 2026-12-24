#!/usr/bin/env python3
"""Compile particle GPU shaders and embed their SPIR-V."""

from __future__ import annotations

import shutil
import subprocess
import sys
from pathlib import Path
import utf8_stdio
from spirv_embed import spv_to_inc

ROOT = Path(__file__).resolve().parents[1]
SHADER_DIR = ROOT / "src" / "modules" / "graphics" / "shaders"
SHADERS = [
    ("particle_resident.comp", "comp", "particle_resident_comp_spv"),
    ("particle_resident_sort.comp", "comp", "particle_resident_sort_comp_spv"),
    ("particle_resident.vert", "vert", "particle_resident_vert_spv"),
    ("particle_resident.frag", "frag", "particle_resident_frag_spv"),
    ("particle_distortion.frag", "frag", "particle_distortion_frag_spv"),
]




def main() -> int:
    glslc = shutil.which("glslc")
    if not glslc:
        raise SystemExit("need glslc on PATH (Vulkan SDK)")
    for name, stage, array_name in SHADERS:
        src = SHADER_DIR / name
        spv = Path(f"{src}.spv")
        result = subprocess.run(
            [glslc, f"-fshader-stage={stage}", str(src), "-o", str(spv),
             "--target-env=vulkan1.2"],
            capture_output=True,
            text=True,
        )
        if result.returncode != 0:
            raise SystemExit(
                f"compile failed for {src.name}:\n"
                f"{result.stderr or result.stdout or '(no output)'}"
            )
        spv_to_inc(spv, array_name, SHADER_DIR / f"{array_name}.inc")
    return 0


if __name__ == "__main__":
    utf8_stdio.enable_utf8_stdio()
    sys.exit(main())
