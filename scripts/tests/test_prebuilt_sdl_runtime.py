"""Reject static-only SDL prefixes before linking multiple state owners."""

from pathlib import Path
import subprocess
import tempfile
import unittest

from scripts import utf8_stdio

ROOT = Path(__file__).resolve().parents[2]


class PrebuiltSdlRuntimeTests(unittest.TestCase):
    def configure(self, prefix, linkage="SHARED", build_type="Debug"):
        script = prefix / "validate.cmake"
        script.write_text(
            'cmake_minimum_required(VERSION 3.21)\n'
            'set(WIN32 TRUE)\n'
            f'set(EVENGINE_MODULE_LINKAGE "{linkage}")\n'
            f'set(CMAKE_BUILD_TYPE "{build_type}")\n'
            f'include("{(ROOT / "cmake/validate_sdl_runtime.cmake").as_posix()}")\n'
            f'eve_validate_prebuilt_sdl_runtime("{prefix.as_posix()}")\n',
            encoding="utf-8",
        )
        return subprocess.run(
            ["cmake", "-P", str(script)], capture_output=True, text=True, encoding="utf-8"
        )

    def test_static_only_is_rejected_for_shared_and_allowed_for_object(self):
        with tempfile.TemporaryDirectory() as directory:
            prefix = Path(directory)
            (prefix / "lib").mkdir()
            (prefix / "lib/SDL2d.lib").touch()
            rejected = self.configure(prefix)
            self.assertNotEqual(rejected.returncode, 0)
            self.assertIn("duplicates window state", " ".join(rejected.stderr.split()))
            self.assertEqual(self.configure(prefix, "OBJECT").returncode, 0)

    def test_debug_and_release_require_matching_runtime_and_import(self):
        for build_type, name in [("Debug", "SDL2d"), ("Release", "SDL2md")]:
            with self.subTest(build_type=build_type), tempfile.TemporaryDirectory() as directory:
                prefix = Path(directory)
                (prefix / "lib").mkdir()
                (prefix / "bin").mkdir()
                (prefix / f"bin/{name}.dll").touch()
                self.assertNotEqual(self.configure(prefix, build_type=build_type).returncode, 0)
                (prefix / f"lib/{name}.lib").touch()
                self.assertEqual(self.configure(prefix, build_type=build_type).returncode, 0)


    def test_object_uses_static_twin_and_shared_uses_import_library(self):
        for build_type, suffix in [("Debug", "d"), ("Release", "md")]:
            with self.subTest(build_type=build_type), tempfile.TemporaryDirectory() as directory:
                prefix = Path(directory)
                (prefix / "lib").mkdir()
                (prefix / f"lib/SDL2{suffix}.lib").touch()
                for linkage, dual_form, expected in [
                    ("OBJECT", False, f"SDL2{suffix}"),
                    ("OBJECT", True, f"SDL2-static{suffix}"),
                    ("SHARED", True, f"SDL2{suffix}"),
                ]:
                    if dual_form:
                        (prefix / f"lib/SDL2-static{suffix}.lib").touch()
                    script = prefix / "link.cmake"
                    script.write_text(
                        'cmake_minimum_required(VERSION 3.21)\n'
                        'set(WIN32 TRUE)\nset(BUILD_PLATFORM webgpu)\n'
                        f'set(CMAKE_BUILD_TYPE {build_type})\n'
                        f'set(EVENGINE_MODULE_LINKAGE {linkage})\n'
                        f'set(EVENGINE_THIRD_PARTY_BINARY_DIR "{prefix.as_posix()}")\n'
                        f'include("{(ROOT / "cmake/thirdparty_libs.cmake").as_posix()}")\n'
                        'eve_thirdparty_libs(libs sdl2)\n'
                        f'if(NOT libs STREQUAL "{expected};SDL2main{suffix}")\n'
                        'message(FATAL_ERROR "unexpected SDL link names: ${libs}")\nendif()\n',
                        encoding="utf-8",
                    )
                    result = subprocess.run(
                        ["cmake", "-P", str(script)], capture_output=True, text=True, encoding="utf-8"
                    )
                    self.assertEqual(result.returncode, 0, result.stderr)


if __name__ == "__main__":
    utf8_stdio.enable_utf8_stdio()
    unittest.main()
