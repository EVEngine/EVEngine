"""Exercise cache isolation, stamp validation, and target toolchain selection."""

import os
import json
import re
import shlex
import shutil
from pathlib import Path
import subprocess
import tempfile
import textwrap
import unittest


ROOT = Path(__file__).resolve().parents[2]
ACTION = ROOT / ".github/actions/restore-third-party/action.yml"
VERIFY = ROOT / ".github/scripts/verify-third-party-cache.sh"
TOOLCHAIN = ROOT / ".github/scripts/identify-third-party-toolchain.sh"


class ThirdPartyCacheTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.bash = "bash"
        if os.name == "nt":
            # PATH may resolve to the WSL launcher, which cannot use native cwd/env paths.
            git = shutil.which("git")
            if git is None:
                raise RuntimeError("Git for Windows is required to run the CI Bash contract")
            candidates = [parent / "bin" / "bash.exe" for parent in Path(git).resolve().parents]
            self.bash = str(next(path for path in candidates if path.is_file()))

    def identity(self, **overrides):
        action = ACTION.read_text(encoding="utf-8")
        script = action.split("        python3 - <<'PY'\n", 1)[1].split("\n        PY", 1)[0]
        output = self.root / "outputs"
        output.write_text("", encoding="utf-8")
        env = {
            **os.environ,
            "CACHE_PLATFORM": "linux",
            "CACHE_CONFIGURATION": "Debug",
            "CACHE_TOOLCHAIN": "gcc-13",
            "CACHE_RECIPE": "recipe-1",
            "CACHE_RUNNER_OS": "Linux",
            "CACHE_RUNNER_ARCH": "X64",
            "CACHE_RUNNER_IMAGE": "ubuntu24",
            "GITHUB_OUTPUT": str(output),
            **overrides,
        }
        subprocess.run(["python3", "-c", textwrap.dedent(script)], env=env, check=True)
        return dict(line.split("=", 1) for line in output.read_text(encoding="utf-8").splitlines())

    def test_windows_object_profile_uses_verified_release_abi_with_assertions(self):
        workflow = (ROOT / ".github/workflows/ci.yml").read_text(encoding="utf-8")
        step = workflow.split("      - name: Build Windows OBJECT Release Spawn profile with assertions\n", 1)[1]
        self.assertIn("PROFILE_BUILD_TYPE: Release", step.split("        run:", 1)[0])
        script = textwrap.dedent(step.split("        run: |\n", 1)[1].split("      - name:", 1)[0])
        selection = script.split("cmake/with-msvc.cmd make.exe profile/configure", 1)[0]
        scripts = self.root / ".github/scripts"
        scripts.mkdir(parents=True)
        shutil.copyfile(VERIFY, scripts / VERIFY.name)
        (self.root / "cmake").mkdir()
        shutil.copyfile(ROOT / "cmake/third_party_pin.cmake", self.root / "cmake/third_party_pin.cmake")
        compiler = self.root / "cmake/msvc-cl.cmd"
        compiler.write_text("compiler fixture", encoding="utf-8")
        linker = self.root / "MSVC tools/Hostx64/x64/link.exe"
        linker.parent.mkdir(parents=True)
        linker.write_text("linker fixture", encoding="utf-8")
        cache = self.root / "build/win32-debug/CMakeCache.txt"
        cache.parent.mkdir(parents=True)
        pin = (ROOT / "cmake/third_party_pin.cmake").read_text(encoding="utf-8").split('"')[1]
        for route in ("runner-temp", "runner temp with spaces"):
            with self.subTest(route=route):
                runner_temp = self.root / route
                prefix = runner_temp / "spawn-third-party-release"
                (prefix / "include").mkdir(parents=True)
                (prefix / "lib").mkdir()
                stamp = prefix / "third-party-version.txt"
                stamp.write_text(f"platform=win32\nbuild_type=Release\naggregate={pin}\ndirty=0\n", encoding="utf-8")
                cache.write_text(
                    f"EVENGINE_TP_INSTALL_PREFIX:INTERNAL={prefix.as_posix()}\r\n"
                    f"CMAKE_LINKER:FILEPATH={linker.as_posix()}\r\n", encoding="utf-8")
                # Stub acquisition only; the real verifier checks the matching ABI and pin.
                probe = ('cygpath() { printf "%s\\n" "$2"; }\n'
                         'python3() { test "$*" = "scripts/third_party_package.py win32 --configuration Release --architecture x86_64 --prefix $RUNNER_TEMP/spawn-third-party-release"; }\n'
                         + selection
                         + '\nprintf "SELECTED=%s\\nCOMMAND=%s\\n" "$prefix" "$PROFILE_CMAKE_COMMAND"\n')
                result = subprocess.run([self.bash, "-euc", probe], cwd=self.root,
                                        env={**os.environ, "RUNNER_TEMP": str(runner_temp)},
                                        capture_output=True, text=True, encoding="utf-8", check=False)
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                self.assertIn(f"SELECTED={prefix.as_posix()}", result.stdout)
                configured_command = result.stdout.split("COMMAND=", 1)[1].strip()
                # Exercise the real Make recipe's outer quoting before Python's
                # command parser: MSVC paths contain spaces on hosted runners.
                recipe = subprocess.run(
                    ["make", "--no-print-directory", "-n", "profile/configure"], cwd=ROOT,
                    env={**os.environ, "PROFILE_CMAKE_COMMAND": configured_command, "PROFILE_BUILD_TYPE": "Release"},
                    capture_output=True, text=True, encoding="utf-8", check=False)
                self.assertEqual(recipe.returncode, 0, recipe.stderr)
                captured = subprocess.run(
                    [self.bash, "-euc", 'python3() { printf "%s\\0" "$@"; }\n' + recipe.stdout],
                    cwd=ROOT, capture_output=True, text=True, encoding="utf-8", check=False)
                self.assertEqual(captured.returncode, 0, captured.stderr)
                arguments = captured.stdout.split("\0")
                self.assertEqual(arguments[arguments.index("--build-type") + 1], "Release")
                command = shlex.split(arguments[arguments.index("--cmake-command") + 1])
                self.assertIn(f"-DCMAKE_C_COMPILER={compiler.resolve().as_posix()}", command)
                self.assertIn(f"-DCMAKE_CXX_COMPILER={compiler.resolve().as_posix()}", command)
                self.assertIn(f"-DCMAKE_LINKER={linker.as_posix()}", command)
                self.assertIn(f"-DEVENGINE_THIRD_PARTY_BINARY_DIR={prefix.as_posix()}", command)
                self.assertIn("-DEVENGINE_ENABLE_ASSERTS=ON", command)
                self.assertIn("-DEVENGINE_ENABLE_STRICT_WARNINGS=ON", command)
                stamp.write_text(f"platform=win32\nbuild_type=Debug\naggregate={pin}\ndirty=0\n", encoding="utf-8")
                rejected = subprocess.run([self.bash, "-euc", probe], cwd=self.root,
                                          env={**os.environ, "RUNNER_TEMP": str(runner_temp)},
                                          capture_output=True, text=True, encoding="utf-8", check=False)
                self.assertNotEqual(rejected.returncode, 0, "Debug ABI must not satisfy Release profile")
                stamp.write_text(f"platform=win32\nbuild_type=Release\naggregate={pin}\ndirty=0\n", encoding="utf-8")
                linker.unlink()
                missing_linker = subprocess.run([self.bash, "-euc", probe], cwd=self.root,
                                               env={**os.environ, "RUNNER_TEMP": str(runner_temp)},
                                               capture_output=True, text=True, encoding="utf-8", check=False)
                self.assertNotEqual(missing_linker.returncode, 0, "Missing MSVC linker must fail closed")
                linker.write_text("linker fixture", encoding="utf-8")

    def test_key_changes_for_each_abi_and_recipe_input(self):
        baseline = self.identity()
        self.assertEqual(baseline, self.identity())
        for field, value in (
            ("CACHE_PLATFORM", "android"),
            ("CACHE_TOOLCHAIN", "gcc-14"),
            ("CACHE_RECIPE", "recipe-2"),
            ("CACHE_RUNNER_OS", "Windows"),
            ("CACHE_RUNNER_ARCH", "ARM64"),
            ("CACHE_RUNNER_IMAGE", "ubuntu26"),
        ):
            with self.subTest(field=field):
                self.assertNotEqual(baseline["key"], self.identity(**{field: value})["key"])

    def test_non_windows_configurations_share_release_dependencies(self):
        for platform in ("linux", "macosx", "android", "ios"):
            with self.subTest(platform=platform):
                debug = self.identity(CACHE_PLATFORM=platform, CACHE_CONFIGURATION="Debug")
                release = self.identity(CACHE_PLATFORM=platform, CACHE_CONFIGURATION="Release")
                self.assertEqual(debug["key"], release["key"])
        debug = self.identity(CACHE_PLATFORM="win32", CACHE_CONFIGURATION="Debug")
        release = self.identity(CACHE_PLATFORM="win32", CACHE_CONFIGURATION="Release")
        self.assertNotEqual(debug["key"], release["key"])

    def test_install_prefix_and_dependency_configuration_match_cmake(self):
        for platform in ("win32", "linux", "macosx", "android", "ios"):
            for configuration in ("Debug", "Release", "RelWithDebInfo"):
                with self.subTest(platform=platform, configuration=configuration):
                    result = self.identity(CACHE_PLATFORM=platform, CACHE_CONFIGURATION=configuration)
                    suffix = "-debug" if configuration == "Debug" else ""
                    self.assertEqual(result["path"], f"build/third-party-binary/{platform}{suffix}")
                    expected_type = configuration if platform == "win32" else "Release"
                    self.assertEqual(result["build-type"], expected_type)

    def verify(self, fields):
        prefix = self.root / "install with spaces"
        (prefix / "include").mkdir(parents=True, exist_ok=True)
        (prefix / "lib").mkdir(exist_ok=True)
        (prefix / "third-party-version.txt").write_text(
            "\n".join(f"{key}={value}" for key, value in fields.items()) + "\n", encoding="utf-8"
        )
        return subprocess.run(
            [self.bash, VERIFY.as_posix(), prefix.as_posix(), "android", "Release"],
            capture_output=True, text=True, encoding="utf-8",
        )

    def test_matching_stamp_is_accepted_and_incompatible_stamps_are_rejected(self):
        pin = (ROOT / "cmake/third_party_pin.cmake").read_text(encoding="utf-8").split('"')[1]
        fields = {"platform": "android", "build_type": "Release", "aggregate": pin, "dirty": "1"}
        result = self.verify(fields)
        self.assertEqual(result.returncode, 0, result.stderr)
        for field, value in (("platform", "ios"), ("build_type", "Debug"), ("aggregate", "0" * 40), ("dirty", "")):
            with self.subTest(field=field):
                result = self.verify({**fields, field: value})
                self.assertNotEqual(result.returncode, 0)

    def test_release_engine_can_restore_debug_lane_release_dependencies(self):
        scripts = self.root / ".github/scripts"
        scripts.mkdir(parents=True)
        shutil.copyfile(VERIFY, scripts / VERIFY.name)
        cmake = self.root / "cmake"
        cmake.mkdir()
        shutil.copyfile(ROOT / "cmake/third_party_pin.cmake", cmake / "third_party_pin.cmake")
        pin = (cmake / "third_party_pin.cmake").read_text(encoding="utf-8").split('"')[1]
        prefix = self.root / "build/third-party-binary/android-debug"
        (prefix / "include").mkdir(parents=True)
        (prefix / "lib").mkdir()
        stamp = prefix / "third-party-version.txt"
        stamp.write_text(f"platform=android\nbuild_type=Release\naggregate={pin}\ndirty=1\n", encoding="utf-8")
        action = ACTION.read_text(encoding="utf-8")
        script = textwrap.dedent(action.rsplit("      run: |\n", 1)[1])
        output = self.root / "restore-outputs"
        env = {
            **os.environ,
            "CACHE_PREFIX": "build/third-party-binary/android",
            "CACHE_PLATFORM": "android",
            "CACHE_BUILD_TYPE": "Release",
            "GITHUB_OUTPUT": output.as_posix(),
        }
        restored = subprocess.run([self.bash, "-ec", script], cwd=self.root, env=env, capture_output=True, text=True, encoding="utf-8")
        self.assertEqual(restored.returncode, 0, restored.stderr)
        self.assertIn("cmake-args=-DEVENGINE_THIRD_PARTY_BINARY_DIR=build/third-party-binary/android-debug", output.read_text(encoding="utf-8"))
        self.assertFalse((self.root / "build/third-party-binary/android").exists())
        stamp.write_text(stamp.read_text(encoding="utf-8").replace("build_type=Release", "build_type=Debug"), encoding="utf-8")
        output.unlink()
        invalid = subprocess.run([self.bash, "-ec", script], cwd=self.root, env=env, capture_output=True, text=True, encoding="utf-8")
        self.assertNotEqual(invalid.returncode, 0)
        self.assertFalse(output.exists())

    def test_verify_uses_resolved_release_prefix_and_package_manifest(self):
        prefix = self.root / "downloaded package with spaces"
        (prefix / "include").mkdir(parents=True)
        (prefix / "lib").mkdir()
        pin_text = (ROOT / "cmake/third_party_pin.cmake").read_text(encoding="utf-8")
        pin = re.search(r'set\(EVENGINE_THIRD_PARTY_PIN "([^"]+)"', pin_text)[1]
        tag = re.search(r'set\(EVENGINE_THIRD_PARTY_RELEASE "([^"]+)"', pin_text)[1]
        (prefix / "third-party-version.txt").write_text(f"aggregate={pin}\nplatform=android\nbuild_type=Release\n", encoding="utf-8")
        manifest = {"schema": "evengine.third-party-package", "version": 1, "platform": "android", "configuration": "Release", "aggregate": pin, "release": tag, "architecture": "arm64"}
        manifest_path = prefix / "eve-third-party-package.json"
        manifest_path.write_text(json.dumps(manifest), encoding="utf-8")
        cache = self.root / "CMakeCache.txt"
        cache.write_text(f"EVENGINE_TP_INSTALL_PREFIX:INTERNAL={prefix.as_posix()}\n", encoding="utf-8")
        command = [self.bash, VERIFY.as_posix(), (self.root / "unused source prefix").as_posix(), "android", "Release", cache.as_posix()]
        valid = subprocess.run(command, capture_output=True, text=True, encoding="utf-8")
        self.assertEqual(valid.returncode, 0, valid.stderr)
        manifest_path.write_text(json.dumps({**manifest, "architecture": "x86_64"}), encoding="utf-8")
        invalid = subprocess.run(command, capture_output=True, text=True, encoding="utf-8")
        self.assertNotEqual(invalid.returncode, 0)
        self.assertIn("architecture", invalid.stderr)

    def test_android_fingerprint_tracks_actual_ndk_and_target_settings(self):
        ndk = self.root / "ndk with spaces"
        ndk.mkdir()
        properties = ndk / "source.properties"
        properties.write_text("Pkg.Revision = 27.3.13750724\n", encoding="utf-8")
        binaries = self.root / "bin"
        binaries.mkdir()
        cmake = binaries / "cmake"
        cmake.write_text("#!/bin/sh\nprintf 'cmake version 3.29.0\\n'\n", encoding="utf-8")
        cmake.chmod(0o755)
        env = {**os.environ, "ANDROID_NDK": ndk.as_posix(), "PATH": str(binaries) + os.pathsep + os.environ["PATH"]}

        def fingerprint(**overrides):
            return subprocess.check_output(
                [self.bash, TOOLCHAIN.as_posix(), "android"], env={**env, **overrides}, text=True, encoding="utf-8"
            )

        baseline = fingerprint(ANDROID_ABI="arm64-v8a", ANDROID_PLATFORM="android-24", ANDROID_STL="c++_shared")
        self.assertNotEqual(baseline, fingerprint(ANDROID_ABI="x86_64"))
        self.assertNotEqual(baseline, fingerprint(ANDROID_PLATFORM="android-26"))
        self.assertNotEqual(baseline, fingerprint(ANDROID_STL="c++_static"))
        properties.write_text("Pkg.Revision = 28.0.0\n", encoding="utf-8")
        self.assertNotEqual(baseline, fingerprint())


@unittest.skipUnless(os.name == "posix" and shutil.which("pwsh"), "POSIX PowerShell is required for the cache probe fixture")
class WindowsCompilerCacheProbeTests(unittest.TestCase):
    def test_embedded_debug_spellings_reach_cache_reuse_but_pdb_flags_are_rejected(self):
        for flag, accepted in (("-Z7", True), ("/Z7", True), ("/Zi", False)):
            with self.subTest(flag=flag), tempfile.TemporaryDirectory() as directory:
                root = Path(directory)
                build = root / "build with spaces"
                (build / "CMakeFiles").mkdir(parents=True)
                (build / "CMakeCache.txt").write_text(
                    "EVENGINE_COMPILER_CACHE:STRING=SCCACHE\nCMAKE_CXX_COMPILER:FILEPATH=cl.exe\n", encoding="utf-8"
                )
                (build / "build.ninja").write_text(f"FLAGS = {flag}\n", encoding="utf-8")
                (build / "CMakeFiles/rules.ninja").write_text("command = sccache cl.exe\n", encoding="utf-8")
                binaries = root / "bin"
                binaries.mkdir()
                fake_cache = binaries / "sccache"
                fake_cache.write_text(
                    '''#!/usr/bin/env python3
import json
import os
from pathlib import Path
import sys

state = Path(os.environ['SCCACHE_DIR']).parent / 'compile-count'
count = int(state.read_text()) if state.exists() else 0
if '--start-server' in sys.argv:
    assert 'SCCACHE_GHA_VERSION' not in os.environ, 'Inherited GHA version still enables the remote backend'
    assert os.environ.get('SCCACHE_GHA_ENABLED') == 'false'
elif '--show-stats' in sys.argv:
    print(json.dumps({'stats': {'cache_hits': {'counts': {'C/C++': max(0, count - 1)}}}}))
elif '--start-server' not in sys.argv and '--stop-server' not in sys.argv:
    output = next(arg[3:] for arg in sys.argv if arg.startswith('/Fo'))
    Path(output).write_bytes(b'cached object')
    state.write_text(str(count + 1))
''', encoding="utf-8"
                )
                fake_cache.chmod(0o755)
                result = subprocess.run(
                    ["pwsh", "-NoProfile", "-File", str(ROOT / ".github/scripts/verify-windows-compiler-cache.ps1"), "-BuildDir", str(build)],
                    env={
                        **os.environ,
                        "PATH": str(binaries) + os.pathsep + os.environ["PATH"],
                        "SCCACHE_GHA_VERSION": "inherited-ci-cache-namespace",
                        "XDG_CONFIG_HOME": str(root / "config"),
                        "XDG_CACHE_HOME": str(root / "cache"),
                        "XDG_DATA_HOME": str(root / "data"),
                    },
                    capture_output=True, text=True, encoding="utf-8",
                )
                if accepted:
                    self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                    self.assertIn("Windows compiler cache verified: 1 cache hit", result.stdout)
                    self.assertEqual((build / "cache-probe/compile-count").read_text(encoding="utf-8"), "2")
                else:
                    self.assertNotEqual(result.returncode, 0)
                    self.assertIn("embedded debug information", result.stderr)
                    self.assertFalse((build / "cache-probe").exists())
