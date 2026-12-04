#!/usr/bin/env python3
"""Regenerate embedded weather SPIR-V from GLSL (requires glslc on PATH)."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import utf8_stdio
from spirv_embed import spv_to_inc

ROOT = Path(__file__).resolve().parents[1]
SHADERS = ROOT / "src/modules/weather/shaders"


def main():
    compiler = shutil.which("glslc")
    if not compiler:
        raise SystemExit("glslc is required; add the Vulkan SDK Bin directory to PATH")
    with tempfile.TemporaryDirectory() as temp:
        for effect in ("weather", "bolt"):
            for stage in ("vert", "frag"):
                name = f"{effect}_{stage}_spv"
                output = Path(temp) / f"{name}.spv"
                subprocess.run([compiler, f"-fshader-stage={stage}",
                                str(SHADERS / f"{effect}_{stage}.glsl"),
                                "-o", str(output)], check=True)
                spv_to_inc(output, name, SHADERS / f"{name}.inc")



if __name__ == "__main__":
    utf8_stdio.enable_utf8_stdio()
    main()
