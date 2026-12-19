#!/usr/bin/env python3
"""Compile the Vulkan reflection-probe compute filter and embed SPIR-V."""

import shutil
import subprocess
from pathlib import Path
import utf8_stdio
from spirv_embed import spv_to_inc

ROOT = Path(__file__).resolve().parents[1]
SHADER = ROOT / "src/modules/graphics/shaders/reflection_probe_filter.comp"


def main() -> None:
    glslc = shutil.which("glslc")
    spv = Path(str(SHADER) + ".spv")
    if glslc:
        command = [glslc, "-fshader-stage=comp", "--target-env=vulkan1.2", str(SHADER),
                   "-o", str(spv)]
    else:
        glslang = shutil.which("glslangValidator")
        if not glslang:
            raise SystemExit("need glslc or glslangValidator on PATH")
        command = [glslang, "-V", "--target-env", "vulkan1.2", "-S", "comp", str(SHADER),
                   "-o", str(spv)]
    subprocess.run(command, check=True)
    spv_to_inc(spv, "reflection_probe_filter_comp_spv", SHADER.parent / "reflection_probe_filter_comp_spv.inc")


if __name__ == "__main__":
    utf8_stdio.enable_utf8_stdio()
    main()
