"""Compiler selection must preserve explicit toolchains and first-configure options."""

import os
from pathlib import Path
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[2]


class MsvcUtf8Tests(unittest.TestCase):
    def select(self, settings, environment=None):
        with tempfile.TemporaryDirectory() as temporary:
            script = Path(temporary) / "select.cmake"
            output = Path(temporary) / "selected.txt"
            script.write_text(
                'set(CMAKE_HOST_WIN32 TRUE)\nset(CMAKE_GENERATOR "Ninja")\n'
                + settings
                + f'\ninclude("{(ROOT / "cmake/msvc_utf8.cmake").as_posix()}")\n'
                + f'file(WRITE "{output.as_posix()}" "${{CMAKE_C_COMPILER}}|${{CMAKE_CXX_COMPILER}}")\n',
                encoding="utf-8",
            )
            env = {key: value for key, value in os.environ.items()
                   if key.upper() not in {"CC", "CXX", "CMAKE_TOOLCHAIN_FILE"}}
            env.update(environment or {})
            subprocess.run(["cmake", "-P", str(script)], check=True, env=env,
                           capture_output=True, encoding="utf-8")
            return output.read_text(encoding="utf-8").split("|")

    def test_native_cl_uses_wrapper_before_identification(self):
        result = self.select('set(CMAKE_C_COMPILER cl)\nset(CMAKE_CXX_COMPILER cl.exe)')
        self.assertEqual(result, [(ROOT / "cmake/msvc-cl.cmd").as_posix()] * 2)

    def test_explicit_compilers_and_environment_are_respected(self):
        result = self.select('set(CMAKE_C_COMPILER clang-cl)\nset(CMAKE_CXX_COMPILER clang++)')
        self.assertEqual(result, ["clang-cl", "clang++"])
        result = self.select('', {"CC": "clang-cl", "CXX": "clang++"})
        self.assertEqual(result, ["", ""])

    def test_toolchain_cache_launcher_and_non_ninja_keep_native_selection(self):
        for setting, env in [
            ('set(CMAKE_TOOLCHAIN_FILE toolchain.cmake)', {}),
            ('', {"CMAKE_TOOLCHAIN_FILE": "toolchain.cmake"}),
            ('set(_eve_ccache_enabled TRUE)', {}),
            ('set(CMAKE_GENERATOR "Visual Studio 18 2026")', {}),
            ('set(CMAKE_HOST_WIN32 FALSE)', {}),
        ]:
            with self.subTest(setting=setting, env=env):
                result = self.select(
                    'set(CMAKE_C_COMPILER cl)\nset(CMAKE_CXX_COMPILER cl.exe)\n' + setting, env)
                self.assertEqual(result, ["cl", "cl.exe"])
