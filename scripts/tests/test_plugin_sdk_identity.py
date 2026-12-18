"""Exercise installed SDK identity generation against real files, without a full engine build."""

import json
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]


class PluginSdkIdentityTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name)
        for directory in ("bin", "include/eve", "share/eve", "lib"):
            (self.root / directory).mkdir(parents=True)
        (self.root / "bin/eve").write_bytes(b"runtime")
        (self.root / "include/eve/Public.h").write_text("public api", encoding="utf-8")
        (self.root / "lib/provider.dylib").write_bytes(b"provider")

    def generate(self, architecture="arm64", configuration="Release"):
        subprocess.run(
            ["cmake", f"-DCMAKE_INSTALL_PREFIX={self.root}", "-DEVE_PLUGIN_OS=macosx",
             f"-DEVE_PLUGIN_ARCH={architecture}", f"-DEVE_PLUGIN_CONFIG={configuration}",
             "-P", str(ROOT / "cmake/sdk/plugin_identity.cmake")],
            check=True, capture_output=True, encoding="utf-8",
        )
        return json.loads((self.root / "share/eve/PLUGIN_SDK.json").read_text(encoding="utf-8"))

    def test_repeated_generation_has_stable_identity_without_local_paths(self):
        first = self.generate()
        self.assertEqual(first, self.generate())
        self.assertNotIn(str(self.root), json.dumps(first))

    def test_runtime_public_header_and_provider_changes_invalidate_identity(self):
        previous = self.generate()["build"]
        for filename in ("bin/eve", "include/eve/Public.h", "lib/provider.dylib"):
            path = self.root / filename
            path.write_bytes(path.read_bytes() + b" changed")
            current = self.generate()["build"]
            self.assertNotEqual(current, previous, filename)
            previous = current

    def test_architecture_and_configuration_are_part_of_identity(self):
        original = self.generate()["build"]
        self.assertNotEqual(original, self.generate(architecture="x86_64")["build"])
        self.assertNotEqual(original, self.generate(configuration="Debug")["build"])

    def test_moving_the_same_sdk_preserves_identity(self):
        first = self.generate()
        destination = self.root.parent / (self.root.name + "-moved")
        original = self.root
        self.root.rename(destination)
        self.addCleanup(lambda: destination.rename(original))
        self.root = destination
        self.assertEqual(first, self.generate())

    def test_relative_install_prefix_matches_root_makefile_install(self):
        expected = self.generate()
        subprocess.run(
            ["cmake", "-DCMAKE_INSTALL_PREFIX=.", "-DEVE_PLUGIN_OS=macosx",
             "-DEVE_PLUGIN_ARCH=arm64", "-DEVE_PLUGIN_CONFIG=Release",
             "-P", str(ROOT / "cmake/sdk/plugin_identity.cmake")],
            cwd=self.root, check=True, capture_output=True, encoding="utf-8",
        )
        actual = json.loads((self.root / "share/eve/PLUGIN_SDK.json").read_text(encoding="utf-8"))
        self.assertEqual(expected, actual)
