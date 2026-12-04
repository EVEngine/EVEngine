"""Exercise the mobile Make recipes without requiring a device or SDK."""

import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[2]
GIT_BASH = Path(os.environ.get("ProgramFiles", "C:/Program Files")) / "Git/bin/bash.exe"
BASH = str(GIT_BASH) if os.name == "nt" and GIT_BASH.is_file() else shutil.which("bash")


@unittest.skipUnless(BASH and shutil.which("make"), "requires Bash and GNU Make")
class MobilePlatformRecipeTests(unittest.TestCase):
    def setUp(self):
        sandbox = tempfile.TemporaryDirectory()
        self.addCleanup(sandbox.cleanup)
        self.fixture = Path(sandbox.name)
        (self.fixture / "bin").mkdir()

    def command(self, name, content):
        path = self.fixture / "bin" / name
        path.write_text("#!/bin/sh\n" + content, encoding="utf-8", newline="\n")
        path.chmod(0o700)

    def make(self, platform, target, *params, **environment):
        env = dict(os.environ, **environment)
        for name in ("MAKEFLAGS", "MFLAGS", "MAKELEVEL"):
            env.pop(name, None)
        recipe = ROOT / f"cmake/platforms/{platform}-run.mk"
        return subprocess.run(
            [BASH, "-c", 'export PATH="$PWD/bin:$PATH"; exec make "$@"', "bash",
             "-f", recipe.as_posix(), target, *params],
            cwd=self.fixture, env=env, capture_output=True, encoding="utf-8", check=False,
            timeout=25,
        )

    def test_android_asset_replacement_keeps_previous_tree_on_rejection(self):
        (self.fixture / "source").mkdir()
        (self.fixture / "source/new.txt").write_text("candidate", encoding="utf-8")
        (self.fixture / "assets/game").mkdir(parents=True)
        previous = self.fixture / "assets/game/old.txt"
        previous.write_text("current", encoding="utf-8")
        target = "ANDROID_ASSETS_GAME=assets/game"
        for source in ("missing", "assets/game"):
            with self.subTest(source=source):
                result = self.make("android", "sync/android-assets", target, f"ANDROID_GAME={source}")
                self.assertNotEqual(result.returncode, 0, result.stdout)
                self.assertEqual(previous.read_text(encoding="utf-8"), "current")
        self.command("cp", "exit 42\n")
        result = self.make("android", "sync/android-assets", target, "ANDROID_GAME=source")
        self.assertNotEqual(result.returncode, 0, result.stdout)
        self.assertEqual(previous.read_text(encoding="utf-8"), "current")
        (self.fixture / "bin/cp").unlink()
        result = self.make("android", "sync/android-assets", target, "ANDROID_GAME=source")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertFalse(previous.exists())
        self.assertEqual((self.fixture / "assets/game/new.txt").read_text(encoding="utf-8"), "candidate")

    def test_ios_requires_a_complete_registry_and_exact_run_counts(self):
        (self.fixture / "eve.app").mkdir()
        self.command("security", "printf 'Apple Development\\n'\n")
        self.command("xcrun", r"""
case "$*" in
  *"--find devicectl"*) exit 0;;
  *"list devices"*)
    [ "$IOS_PROBE" != no-device ] && printf 'Fixture available 01234567-ABCD-ABCD-ABCD-012345678901\n'; exit 0;;
  *"device install app"*) exit 0;;
  *"--list-test-cases"*)
    [ "$IOS_PROBE" = discover-fail ] && exit 42
    [ "$IOS_PROBE" != empty ] && printf 'EVEngineTest: case.a\talpha.cpp:10\n'
    if [ "$IOS_PROBE" != empty ] && [ "$IOS_PROBE" != truncated-list ]; then
       printf 'EVEngineTest: case.b\talpha.cpp:20\nEVEngineTest: case.c\tbeta.cpp:30\n'
    fi
    printf 'EVEngineTest: unit_test ios done code=0 stdout-lines=3\n'; exit 0;;
  *"alpha.cpp"*|*"beta.cpp"*)
    [ "$IOS_PROBE" = launch-fail ] && exit 43
    [ "$IOS_PROBE" = empty-log ] && exit 0
    expected=1
    case "$*" in *"alpha.cpp"*) expected=2;; esac
    case "$IOS_PROBE" in
      zero) expected=0;;
      bad-count) expected=4;;
      failed-case) printf 'EVEngineTest: TEST CASE:   %s 0 1 0\n' "$expected"; expected=skip;;
      truncated-summary) printf 'EVEngineTest: TEST CASE:   %s\n' "$expected"; expected=skip;;
    esac
    [ "$expected" = skip ] || printf 'EVEngineTest: TEST CASE:   %s 0 0 0\n' "$expected"
    [ "$IOS_PROBE" = absent-completion ] || printf 'EVEngineTest: unit_test ios done code=0 stdout-lines=0\n'
    exit 0;;
esac
exit 2
""")
        args = ("IOS_TEST_APP=eve.app", "IOS_TEST_BUNDLE_ID=com.example.test")
        for mode in ("no-device", "discover-fail", "empty", "truncated-list", "launch-fail", "empty-log",
                     "zero", "bad-count", "failed-case", "truncated-summary", "absent-completion"):
            with self.subTest(mode=mode):
                result = self.make("ios", "run/ios-test-all-debug", *args, f"IOS_TEST_RESULTS={mode}", IOS_PROBE=mode)
                self.assertNotEqual(result.returncode, 0, result.stdout)
        result = self.make("ios", "run/ios-test-all-debug", *args, "IOS_TEST_RESULTS=valid", IOS_PROBE="valid")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("PASS alpha.cpp (2 cases)", result.stdout)
        self.assertIn("PASS beta.cpp (1 cases)", result.stdout)
