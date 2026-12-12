#!/usr/bin/env python3
"""Compile graphics global-illumination GLSL fragments to SPIR-V C++ include arrays."""

from __future__ import annotations

import subprocess
import sys
import shutil
from pathlib import Path
import utf8_stdio
from spirv_embed import spv_to_inc

ROOT = Path(__file__).resolve().parents[1]
SHADER_DIR = ROOT / "src" / "modules" / "graphics" / "shaders"

FRAGS = [
    "gi_ssgi.frag",
]




def compile_frag(src: Path) -> Path:
    out = src.with_suffix(".spv")
    glslc = shutil.which("glslc")
    glslang = shutil.which("glslangValidator")
    if glslc:
        cmd = [glslc, "-fshader-stage=frag", str(src), "-o", str(out)]
    elif glslang:
        cmd = [glslang, "-V", "-S", "frag", "--target-env", "vulkan1.2", str(src),
               "-o", str(out)]
    else:
        raise SystemExit("need glslc or glslangValidator on PATH (Vulkan SDK)")
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode != 0:
        raise SystemExit(f"shader compile failed for {src.name}:\n{r.stderr or r.stdout}")
    return out


def main() -> int:
    if not SHADER_DIR.is_dir():
        raise SystemExit(f"missing shader dir: {SHADER_DIR}")
    for name in FRAGS:
        src = SHADER_DIR / name
        if not src.is_file():
            raise SystemExit(f"missing {src}")
        spv = compile_frag(src)
        stem = src.stem
        array = f"{stem}_frag_spv"
        spv_to_inc(spv, array, SHADER_DIR / f"{stem}_frag_spv.inc")
        spv.unlink(missing_ok=True)
    return 0


if __name__ == "__main__":
    utf8_stdio.enable_utf8_stdio()
    sys.exit(main())
