#!/usr/bin/env python3
"""Compile mesh3d / mesh3d_clustered GLSL to SPIR-V C++ include arrays.

Uses glslangValidator (or glslc if present). Supports #include via
GL_GOOGLE_include_directive and -I on the shaders directory.

Writes both:
  - mesh3d.frag.spv (tracked binary artifact)
  - mesh3d_frag_spv.inc (embedded in the engine)
"""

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
    ("mesh3d_mtoon.vert", "vert"),
    ("mesh3d_mtoon.frag", "frag"),
    ("scene_tonemap.frag", "frag"),
    ("mesh3d.vert", "vert"),
    ("mesh3d.frag", "frag"),
    ("mesh3d_gpudriven.vert", "vert"),
    ("mesh3d_gpudriven.frag", "frag"),
    ("mesh3d_clustered.vert", "vert"),
    ("mesh3d_clustered.frag", "frag"),
    ("mesh3d_hair.vert", "vert"),
    ("mesh3d_hair.frag", "frag"),
    ("mesh3d_grass.vert", "vert"),
    ("mesh3d_grass.frag", "frag"),
    ("mesh3d_gbuffer.vert", "vert"),
    ("mesh3d_gbuffer.frag", "frag"),
    ("mesh3d_gbuffer_instanced.vert", "vert"),
    ("mesh3d_gbuffer_instanced.frag", "frag"),
    ("mesh3d_gbuffer_alpha.frag", "frag"),
    ("mesh3d_gbuffer_skin.vert", "vert"),
    ("mesh3d_gbuffer_skin.frag", "frag"),
    ("mesh3d_gbuffer_skin_alpha.frag", "frag"),
    ("mesh3d_shadow_skin.vert", "vert"),
    ("mesh3d_shadow_skin_alpha.frag", "frag"),
    ("mesh3d_shadow_alpha.vert", "vert"),
    ("mesh3d_shadow_alpha.frag", "frag"),
    ("mesh3d_gbuffer_vis.vert", "vert"),
    ("mesh3d_gbuffer_vis.frag", "frag"),
    ("mesh3d_gbuffer_vgvis.vert", "vert"),
    ("mesh3d_gbuffer_vgvis.frag", "frag"),
    ("resolve_vis.vert", "vert"),
    ("resolve_vis.frag", "frag"),
    ("mesh3d_toon.vert", "vert"),
    ("deferred_lighting.vert", "vert"),
    ("deferred_lighting.frag", "frag"),
]




def compile_one(src: Path, stage: str) -> Path:
    # Repo convention: mesh3d.frag.spv alongside the GLSL source.
    out = Path(str(src) + ".spv")
    glslc = shutil.which("glslc")
    if glslc:
        cmd = [
            glslc,
            f"-fshader-stage={stage}",
            f"-I{SHADER_DIR}",
            str(src),
            "-o",
            str(out),
        ]
        # The GPU-driven path uses descriptor indexing (nonuniform() sampling),
        # which requires a 1.2 target environment for glslc's SPIR-V emission.
        if "gpudriven" in src.name:
            cmd.append("--target-env=vulkan1.2")
    else:
        validator = shutil.which("glslangValidator")
        if not validator:
            raise SystemExit("need glslc or glslangValidator on PATH")
        cmd = [
            validator,
            "-V",
            "-S",
            stage,
            f"-I{SHADER_DIR}",
            str(src),
            "-o",
            str(out),
        ]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode != 0:
        raise SystemExit(
            f"compile failed for {src.name}:\n{r.stderr or r.stdout or '(no output)'}"
        )
    return out


def main() -> int:
    if not SHADER_DIR.is_dir():
        raise SystemExit(f"missing shader dir: {SHADER_DIR}")
    for name, stage in SHADERS:
        src = SHADER_DIR / name
        if not src.is_file():
            raise SystemExit(f"missing {src}")
        spv = compile_one(src, stage)
        stem = src.stem  # mesh3d / mesh3d_clustered
        array = f"{stem}_{stage}_spv"
        spv_to_inc(spv, array, SHADER_DIR / f"{stem}_{stage}_spv.inc")
    return 0


if __name__ == "__main__":
    utf8_stdio.enable_utf8_stdio()
    sys.exit(main())
