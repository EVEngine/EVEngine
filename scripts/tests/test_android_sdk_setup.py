"""Run the Android setup shell against a controlled sdkmanager installation."""

import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]


@unittest.skipUnless(shutil.which("bash"), "Android setup requires Bash")
class AndroidSetupTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.sdk = self.root / "sdk"
        self.manager = self.sdk / "cmdline-tools/latest/bin/sdkmanager"
        self.manager.parent.mkdir(parents=True)
        self.env_file = self.root / "github-env"

    def run_setup(self, body):
        self.manager.write_text("#!/usr/bin/env bash\nset -eu\n" + body, encoding="utf-8")
        self.manager.chmod(0o755)
        environment = dict(os.environ, ANDROID_HOME=self.sdk.as_posix(),
                           ANDROID_API="34", ANDROID_NDK_VERSION="27.3.13750724",
                           GITHUB_ENV=self.env_file.as_posix(),
                           GITHUB_PATH=(self.root / "github-path").as_posix())
        return subprocess.run(
            [shutil.which("bash"), (ROOT / ".github/scripts/setup-android-sdk.sh").as_posix()],
            env=environment, capture_output=True, encoding="utf-8", timeout=20, check=False,
        )

    def test_install_failure_cannot_select_another_ndk(self):
        old = self.sdk / "ndk/26/build/cmake/android.toolchain.cmake"
        old.parent.mkdir(parents=True)
        old.touch()
        result = self.run_setup("exit 7\n")
        self.assertEqual(result.returncode, 7, result.stdout + result.stderr)
        self.assertFalse(self.env_file.exists())

    def test_successful_exit_without_requested_packages_is_rejected(self):
        result = self.run_setup("exit 0\n")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("Requested Android NDK", result.stdout)
        self.assertFalse(self.env_file.exists())

    def test_success_ignores_yes_sigpipe_and_publishes_exact_ndk(self):
        result = self.run_setup('''
sdk="${1#--sdk_root=}"
mkdir -p "$sdk/platform-tools" "$sdk/platforms/android-34" "$sdk/build-tools/34.0.0" \\
  "$sdk/ndk/27.3.13750724/build/cmake"
touch "$sdk/ndk/27.3.13750724/build/cmake/android.toolchain.cmake"
exit 0
''')
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("/ndk/27.3.13750724", self.env_file.read_text(encoding="utf-8"))
        # A fully provisioned SDK must not invoke the installer again.
        result = self.run_setup("exit 19\n")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)


if __name__ == "__main__":
    unittest.main()
