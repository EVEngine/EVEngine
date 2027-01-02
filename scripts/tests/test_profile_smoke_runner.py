"""Profile admission must execute every required smoke, including playback."""

import argparse
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))
import profile_matrix  # noqa: E402


class ProfileSmokeRunnerTests(unittest.TestCase):
    def test_build_type_defaults_to_debug_and_accepts_release(self):
        for option, expected in (([], "Debug"), (["--build-type", "Release"], "Release")):
            with self.subTest(expected=expected), mock.patch.object(profile_matrix, "run_command") as run:
                self.assertEqual(profile_matrix.main(["--profile", "spawn-rpg-only", "--configure", *option]), 0)
                self.assertIn(f"-DCMAKE_BUILD_TYPE={expected}", run.call_args.args[0])

    def make_binary(self, directory, name):
        path = directory / name
        path.write_text("fixture", encoding="utf-8")
        path.chmod(0o755)
        return path

    def test_web_profile_requires_platform_bridge_probe(self):
        with tempfile.TemporaryDirectory() as temporary:
            directory = Path(temporary) / "web"
            directory.mkdir()
            names = ["eve_capability_present_check", "eve_capability_absent_check", "eve_web_platform_check"]
            for name in names[:2]:
                self.make_binary(directory, name + ".js")
            args = argparse.Namespace(build_root=temporary)
            with mock.patch.object(profile_matrix, "run_command") as run:
                with self.assertRaisesRegex(RuntimeError, "eve_web_platform_check"):
                    profile_matrix.run_smoke(args, "web")
                run.assert_not_called()
                self.make_binary(directory, names[-1] + ".js")
                profile_matrix.run_smoke(args, "web")
                self.assertEqual([Path(call.args[0][1]).stem for call in run.call_args_list], names)

    def test_missing_playback_or_capability_is_not_success(self):
        with tempfile.TemporaryDirectory() as temporary:
            directory = Path(temporary) / "physics-bake-only"
            directory.mkdir()
            self.make_binary(directory, "eve_capability_present_check")
            absent = self.make_binary(directory, "eve_capability_absent_check")
            args = argparse.Namespace(build_root=temporary)
            with mock.patch.object(profile_matrix, "run_command") as run:
                with self.assertRaisesRegex(RuntimeError, "eve_bake_playback_check"):
                    profile_matrix.run_smoke(args, "physics-bake-only")
                run.assert_not_called()
                self.make_binary(directory, "eve_bake_playback_check")
                absent.unlink()
                with self.assertRaisesRegex(RuntimeError, "eve_capability_absent_check"):
                    profile_matrix.run_smoke(args, "physics-bake-only")
                run.assert_not_called()

    def test_script_profile_requires_and_runs_vm_probe(self):
        with tempfile.TemporaryDirectory() as temporary:
            profile = "physics-bake-script-only"
            directory = Path(temporary) / profile
            directory.mkdir()
            names = ["eve_capability_present_check", "eve_capability_absent_check", "eve_bake_playback_check"]
            for name in names:
                self.make_binary(directory, name)
            args = argparse.Namespace(build_root=temporary)
            with mock.patch.object(profile_matrix, "run_command") as run:
                with self.assertRaisesRegex(RuntimeError, "eve_bake_script_check"):
                    profile_matrix.run_smoke(args, profile)
                run.assert_not_called()
                self.make_binary(directory, "eve_bake_script_check")
                with mock.patch.object(os, "access", return_value=True):
                    profile_matrix.run_smoke(args, profile)
                self.assertEqual([Path(call.args[0][0]).name for call in run.call_args_list],
                                 names + ["eve_bake_script_check"])

    def test_render_profile_runs_process_isolated_ctest(self):
        with tempfile.TemporaryDirectory() as temporary:
            profile = "physics-bake-render"
            directory = Path(temporary) / profile
            directory.mkdir()
            for name in ("eve_capability_present_check", "eve_capability_absent_check"):
                self.make_binary(directory, name)
            args = argparse.Namespace(build_root=temporary)
            with mock.patch.object(profile_matrix, "run_command") as run:
                with mock.patch.object(os, "access", return_value=True):
                    profile_matrix.run_smoke(args, profile)
                self.assertEqual(run.call_args_list[-1].args[0],
                                 ["ctest", "--test-dir", str(directory), "--no-tests=error",
                                  "--output-on-failure", "-R", "^bake.render."])

    def test_spawn_core_profiles_require_real_process_isolated_contracts(self):
        for profile in ("spawn-core-only", "spawn-content-only", "spawn-rpg-only"):
            with self.subTest(profile=profile), tempfile.TemporaryDirectory() as temporary:
                directory = Path(temporary) / profile
                directory.mkdir()
                for name in ("eve_capability_present_check", "eve_capability_absent_check"):
                    self.make_binary(directory, name)
                args = argparse.Namespace(build_root=temporary)
                command = ["ctest", "--test-dir", str(directory / "profile/spawn"),
                           "--no-tests=error", "--output-on-failure"]
                with mock.patch.object(profile_matrix, "run_command") as run:
                    profile_matrix.run_smoke(args, profile)
                    self.assertEqual(run.call_args_list[-1].args[0], command)

                def fail_contracts(actual, cwd):
                    if actual[0] == "ctest":
                        raise subprocess.CalledProcessError(1, actual)

                with mock.patch.object(profile_matrix, "run_command", side_effect=fail_contracts):
                    with self.assertRaises(subprocess.CalledProcessError):
                        profile_matrix.run_smoke(args, profile)

    def test_map_runtime_requires_real_contracts_then_smokes_matching_examples(self):
        with tempfile.TemporaryDirectory() as temporary:
            profile = "spawn-map-rts-runtime"
            directory = Path(temporary) / profile
            directory.mkdir()
            for name in ("eve_capability_present_check", "eve_capability_absent_check"):
                self.make_binary(directory, name)
            args = argparse.Namespace(build_root=temporary)
            with mock.patch.object(profile_matrix, "run_command") as run:
                with self.assertRaisesRegex(RuntimeError, "native host missing"):
                    profile_matrix.run_smoke(args, profile)
                self.assertTrue(any("profile/rts_spawn" in " ".join(call.args[0]) for call in run.call_args_list))
            host = directory / "src/engine"
            host.mkdir(parents=True)
            self.make_binary(host, "eve.exe" if os.name == "nt" else "eve")
            with mock.patch.object(profile_matrix, "run_command") as run:
                profile_matrix.run_smoke(args, profile)
                self.assertEqual(run.call_args_list[-1].args[0],
                    ["bash", "scripts/smoke_examples.sh", "spawn-rts-reinforcements"])
                self.assertEqual(run.call_args_list[-1].kwargs["env"]["EVE"], str(host / ("eve.exe" if os.name == "nt" else "eve")))

    def test_exe_playback_failure_propagates(self):
        with tempfile.TemporaryDirectory() as temporary:
            directory = Path(temporary) / "physics-bake-only"
            directory.mkdir()
            for name in ("eve_capability_present_check", "eve_capability_absent_check", "eve_bake_playback_check"):
                self.make_binary(directory, name + ".exe")
            args = argparse.Namespace(build_root=temporary)
            seen = []

            def execute(command, cwd):
                seen.append(Path(command[0]).name)
                if seen[-1] == "eve_bake_playback_check.exe":
                    raise subprocess.CalledProcessError(1, command)

            with mock.patch.object(profile_matrix, "run_command", side_effect=execute):
                with mock.patch.object(os, "access", return_value=True):
                    with self.assertRaises(subprocess.CalledProcessError):
                        profile_matrix.run_smoke(args, "physics-bake-only")
            self.assertEqual(seen, ["eve_capability_present_check.exe", "eve_capability_absent_check.exe",
                                    "eve_bake_playback_check.exe"])
