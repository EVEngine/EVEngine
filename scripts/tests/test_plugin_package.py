"""Compile a real shared library and exercise the SDK's project-plugin package producer."""

import hashlib
import json
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]


class PluginPackageTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name)
        self.source = self.root / "source"
        self.build = self.root / "build"
        self.source.mkdir()
        metadata = self.root / "sdk/share/eve"
        metadata.mkdir(parents=True)
        self.identity = {"schema": "eve.plugin.sdk", "version": 1, "build": "exact-test-sdk",
                         "os": "windows", "architecture": "x86_64", "configuration": "Release"}
        (metadata / "PLUGIN_SDK.json").write_text(json.dumps(self.identity), encoding="utf-8")
        contract = {"schema": "eve.plugin.config-contract", "version": 1,
                    "configSchema": "test.package.config", "configVersion": 1, "fields": {}}
        (self.source / "contract.json").write_text(json.dumps(contract), encoding="utf-8")
        (self.source / "defaults.json").write_text(
            json.dumps({"schema": "test.package.config", "version": 1}), encoding="utf-8")
        (self.source / "plugin.cpp").write_text('extern "C" int eve_plugin_init() { return 0; }\n', encoding="utf-8")
        (self.source / "CMakeLists.txt").write_text(f"""
cmake_minimum_required(VERSION 3.21)
project(PluginPackageFixture CXX)
include("{(ROOT / 'cmake/EVEnginePlugin.cmake').as_posix()}")
set(EVENGINE_ROOT "{(self.root / 'sdk').as_posix()}")
add_library(fixture SHARED plugin.cpp)
eve_package_plugin(fixture ID test-plugin VERSION 1.0.0
    CONFIG_CONTRACT "${{CMAKE_CURRENT_SOURCE_DIR}}/contract.json"
    DEFAULT_CONFIG "${{CMAKE_CURRENT_SOURCE_DIR}}/defaults.json")
""", encoding="utf-8")

    def run_cmake(self, command, success=True):
        result = subprocess.run(command, capture_output=True, encoding="utf-8", check=False)
        if success:
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        else:
            self.assertNotEqual(result.returncode, 0)
        return result

    def configure(self, configuration="Release"):
        self.run_cmake(["cmake", "-G", "Ninja", "-S", str(self.source), "-B", str(self.build),
                        f"-DCMAKE_BUILD_TYPE={configuration}"])

    def test_real_binary_produces_locked_runtime_file_without_development_files(self):
        self.configure()
        self.run_cmake(["cmake", "--build", str(self.build), "--target", "fixture_package"])
        directory = self.build / "fixture-package/Release"
        package = json.loads((directory / "plugin.json").read_text(encoding="utf-8"))
        self.assertEqual(package["id"], "test-plugin")
        self.assertEqual(package["sdk"], {k: v for k, v in self.identity.items() if k not in ("schema", "version")})
        entry = directory / package["entry"]
        self.assertEqual(package["files"][entry.name], hashlib.sha256(entry.read_bytes()).hexdigest())
        self.assertEqual({p.name for p in directory.iterdir()}, {"plugin.json", entry.name})
        original = (directory / "plugin.json").read_bytes()
        self.run_cmake(["cmake", "--build", str(self.build), "--target", "fixture_package"])
        self.assertEqual(original, (directory / "plugin.json").read_bytes())
        self.assertNotIn(str(self.root), original.decode("utf-8"))

    def test_debug_plugin_cannot_be_packaged_with_release_sdk(self):
        self.configure(configuration="Debug")
        result = self.run_cmake(["cmake", "--build", str(self.build), "--target", "fixture_package"], success=False)
        self.assertIn("must match", result.stdout + result.stderr)
        self.assertFalse((self.build / "fixture-package/Debug/plugin.json").exists())

    def add_runtime_dependency(self, path):
        cmake = self.source / "CMakeLists.txt"
        text = cmake.read_text(encoding="utf-8")
        text = text.replace('DEFAULT_CONFIG "${CMAKE_CURRENT_SOURCE_DIR}/defaults.json")',
                            'DEFAULT_CONFIG "${CMAKE_CURRENT_SOURCE_DIR}/defaults.json"\n'
                            f'    RUNTIME_FILES "{path.as_posix()}")')
        cmake.write_text(text, encoding="utf-8")

    def test_explicit_runtime_dependency_is_copied_hashed_and_updated(self):
        dependency = self.source / "runtime.dep"
        dependency.write_bytes(b"first-runtime")
        self.add_runtime_dependency(dependency)
        self.configure()
        self.run_cmake(["cmake", "--build", str(self.build), "--target", "fixture_package"])
        directory = self.build / "fixture-package/Release"
        manifest = json.loads((directory / "plugin.json").read_text(encoding="utf-8"))
        self.assertEqual((directory / dependency.name).read_bytes(), dependency.read_bytes())
        self.assertEqual(manifest["files"][dependency.name], hashlib.sha256(dependency.read_bytes()).hexdigest())
        dependency.write_bytes(b"second-runtime")
        self.run_cmake(["cmake", "--build", str(self.build), "--target", "fixture_package"])
        updated = json.loads((directory / "plugin.json").read_text(encoding="utf-8"))
        self.assertNotEqual(manifest["files"][dependency.name], updated["files"][dependency.name])
        self.assertEqual((directory / dependency.name).read_bytes(), b"second-runtime")

    def test_runtime_dependency_cannot_replace_manifest(self):
        dependency = self.source / "plugin.json"
        dependency.write_text("{}", encoding="utf-8")
        self.add_runtime_dependency(dependency)
        self.configure()
        result = self.run_cmake(["cmake", "--build", str(self.build), "--target", "fixture_package"], success=False)
        self.assertIn("filename collision", result.stdout + result.stderr)
        self.assertFalse((self.build / "fixture-package/Release/plugin.json").exists())

    def test_runtime_dependency_directory_is_rejected(self):
        dependency = self.source / "directory.dep"
        dependency.mkdir()
        self.add_runtime_dependency(dependency)
        self.configure()
        result = self.run_cmake(["cmake", "--build", str(self.build), "--target", "fixture_package"], success=False)
        self.assertIn("explicit regular absolute files", result.stdout + result.stderr)
