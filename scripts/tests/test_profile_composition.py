"""Profile contracts must inspect build fragments only when actually composed."""

from pathlib import Path
import sys
import tempfile
import unittest
import subprocess

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import profile_matrix


class ProfileCompositionTests(unittest.TestCase):
    def test_every_profile_matches_actual_cmake_module_and_link_order(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            probe = root / "profiles.cmake"
            probe.write_text(
                'cmake_minimum_required(VERSION 3.21)\n'
                f'include("{profile_matrix.manifest.MANIFEST.as_posix()}")\n'
                'foreach(profile IN LISTS EVE_PROFILES)\n'
                '  set(EVENGINE_PROFILE "${profile}")\n'
                '  eve_resolve_modules()\n'
                '  file(WRITE "${OUTPUT}/${profile}.txt" "${EVE_ENABLED_MODULES}\\n${EVE_THIRDPARTY_GROUPS}\\n")\n'
                'endforeach()\n', encoding="utf-8")
            result = subprocess.run(["cmake", f"-DOUTPUT={root.as_posix()}", "-P", str(probe)],
                                    capture_output=True, encoding="utf-8", check=False)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            for profile in profile_matrix.PROFILE_DEFINITIONS["EVE_PROFILES"]:
                with self.subTest(profile=profile):
                    rows = (root / f"{profile}.txt").read_text(encoding="utf-8").splitlines()
                    expected = tuple(row.split(";") if row else [] for row in rows)
                    self.assertEqual(profile_matrix.resolve(profile), expected)
            self.assertIn("platform_event", profile_matrix.resolve("headless")[0])
            self.assertIn("pixelworld", profile_matrix.resolve("headless")[0])

    def test_only_included_owner_settings_supply_profile_evidence(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "physics").mkdir()
            owner = root / "physics/BuildSettings.cmake"
            owner.write_text("add_library(EVPhysicsCoreCheck OBJECT physics/World.cpp)\n", encoding="utf-8")
            hub = root / "CMakeLists.txt"
            hub.write_text("# no physics inclusion\n", encoding="utf-8")
            self.assertNotIn("EVPhysicsCoreCheck", profile_matrix.module_build_text(root))
            hub.write_text('include("${CMAKE_CURRENT_SOURCE_DIR}/physics/BuildSettings.cmake")\n', encoding="utf-8")
            self.assertIn("EVPhysicsCoreCheck", profile_matrix.module_build_text(root))
            owner.unlink()
            with self.assertRaises(FileNotFoundError):
                profile_matrix.module_build_text(root)
