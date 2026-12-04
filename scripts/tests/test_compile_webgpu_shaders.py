"""Failure propagation for the optional GLSL-to-WGSL build step."""

import contextlib
import io
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))

import compile_webgpu_shaders  # noqa: E402


class CompileWebgpuShadersTests(unittest.TestCase):
    def run_with_failure(self, failure, successful_calls=()):
        scratch = ROOT / "build" / "webgpu-shader-tests"
        scratch.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=scratch) as directory, patch.object(tempfile, "tempdir", str(scratch)):
            shader = Path(directory) / "broken.frag"
            shader.write_text("#version 450\nvoid main() {}\n", encoding="utf-8")
            stderr = io.StringIO()
            argv = ["compile_webgpu_shaders.py", "--shaders-dir", directory,
                    "--glslc", "fake-glslc", "--tint", "fake-tint"]
            with patch.object(sys, "argv", argv), patch(
                "compile_webgpu_shaders.subprocess.run",
                side_effect=[*successful_calls, failure],
            ), contextlib.redirect_stderr(stderr):
                result = compile_webgpu_shaders.main()
            self.assertEqual(result, 1)
            self.assertFalse(shader.with_suffix(".frag_wgsl.inc").exists())
            return stderr.getvalue()

    def test_pbr_gbuffer_generates_both_stages_from_canonical_sources(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            shaders, scratch = root / "shaders", root / "scratch"
            shaders.mkdir()
            scratch.mkdir()
            for stage in ("vert", "frag"):
                canonical = ROOT / "src/modules/graphics/shaders" / f"pbr_surface.{stage}"
                (shaders / canonical.name).write_bytes(canonical.read_bytes())
            for helper in ("temporal_surface_vertex.glsl", "temporal_surface_fragment.glsl"):
                (shaders / helper).write_text("// owned motion helper\n", encoding="utf-8")
            seen = []

            def compile_variant(source, *unused):
                seen.append(source.name)
                self.assertIn("#define EVE_PBR_GBUFFER 1", source.read_text(encoding="utf-8"))
                source.with_suffix(source.suffix + "_wgsl.inc").write_text(source.name, encoding="utf-8")

            with patch.object(compile_webgpu_shaders, "compile_one", side_effect=compile_variant):
                compile_webgpu_shaders.compile_pbr_gbuffer(shaders, "glslc", None, "tint", scratch)
            self.assertEqual(seen, ["pbr_gbuffer.vert", "pbr_gbuffer.frag"])
            for stage in ("vert", "frag"):
                self.assertEqual((shaders / f"pbr_gbuffer.{stage}_wgsl.inc").read_text(encoding="utf-8"),
                                 f"pbr_gbuffer.{stage}")

    def test_glsl_compiler_failure_is_fatal_and_reports_stderr(self):
        failure = subprocess.CalledProcessError(1, ["fake-glslc"], stderr=b"GLSL parse error on line 2")
        error = self.run_with_failure(failure)
        self.assertIn("broken.frag", error)
        self.assertIn("GLSL parse error on line 2", error)

    def test_tint_failure_is_fatal_and_reports_stderr(self):
        success = subprocess.CompletedProcess(["fake-glslc"], 0)
        failure = subprocess.CalledProcessError(1, ["fake-tint"], stderr=b"WGSL validation failed")
        error = self.run_with_failure(failure, [success])
        self.assertIn("broken.frag", error)
        self.assertIn("WGSL validation failed", error)


if __name__ == "__main__":
    unittest.main()
