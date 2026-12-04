"""SDK shell setup must work with absent and pre-existing optional variables."""
import os
import json
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]


@unittest.skipUnless(os.name != "nt" and shutil.which("bash"), "requires POSIX Bash")
class ResolveVulkanMacosTests(unittest.TestCase):
    def test_selects_moltenvk_manifest_instead_of_scanning_sdk_directory(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            sdk = root / "SDK with spaces" / "macOS"
            (sdk / "lib").mkdir(parents=True)
            (sdk / "lib/libvulkan.dylib").touch()
            manifests = sdk / "share/vulkan/icd.d"
            manifests.mkdir(parents=True)
            for name in ("MoltenVK_icd.json", "kosmickrisp_icd.json"):
                (manifests / name).write_text("{}", encoding="utf-8")
            (sdk / "setup-env.sh").write_text(
                'export VK_ICD_FILENAMES="$VULKAN_SDK/share/vulkan/icd.d/"\n', encoding="utf-8")
            env = dict(os.environ, VULKAN_SDK=str(sdk), HOME=str(root), GITHUB_ENV=str(root / "env"))
            result = subprocess.run(["bash", str(ROOT / ".github/scripts/resolve-vulkan-macos.sh"), str(sdk)],
                                    env=env, capture_output=True, text=True, encoding="utf-8", check=False)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            exported = (root / "env").read_text(encoding="utf-8").splitlines()
            self.assertIn(f"VK_ICD_FILENAMES={manifests / 'MoltenVK_icd.json'}", exported)

    def test_optional_pkg_config_path_is_initialized_and_preserved(self):
        for existing in (None, "/custom/pkgconfig"):
            with self.subTest(existing=existing), tempfile.TemporaryDirectory() as directory:
                root = Path(directory)
                sdk = root / "SDK" / "1.4.363.0" / "macOS"
                (sdk / "lib").mkdir(parents=True)
                (sdk / "lib" / "libvulkan.dylib").touch()
                (sdk.parent / "iOS/lib/MoltenVK.xcframework/ios-arm64/MoltenVK.framework").mkdir(parents=True)
                (sdk.parent / "setup-env.sh").write_text(
                    'export PKG_CONFIG_PATH="/sdk/pkgconfig:$PKG_CONFIG_PATH"\n', encoding="utf-8")
                script = root / "resolve.sh"
                script.write_text((ROOT / ".github/scripts/resolve-vulkan-macos.sh").read_text(
                    encoding="utf-8") + '\nprintf "RESULT=%s\\n" "$PKG_CONFIG_PATH"\n', encoding="utf-8")
                env = dict(os.environ, VULKAN_SDK=str(sdk), HOME=str(root), GITHUB_ENV=str(root / "env"))
                env.pop("PKG_CONFIG_PATH", None)
                env.pop("MVK_CONFIG_USE_MTLHEAP", None)
                if existing is not None:
                    env["PKG_CONFIG_PATH"] = existing
                    env["MVK_CONFIG_USE_MTLHEAP"] = "2"
                result = subprocess.run(["bash", str(script), str(root / "SDK")], env=env,
                                        capture_output=True, text=True, encoding="utf-8", check=False)
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                self.assertIn("RESULT=/sdk/pkgconfig:" + (existing or ""), result.stdout)
                exported = (root / "env").read_text(encoding="utf-8").splitlines()
                self.assertIn("MVK_CONFIG_USE_MTLHEAP=" + ("0" if existing is None else "2"), exported)


@unittest.skipUnless(shutil.which("cmake"), "requires CMake")
class BundledManifestTests(unittest.TestCase):
    def test_installed_manifest_uses_relocatable_path(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            sdk = root / "SDK with spaces"
            (sdk / "lib").mkdir(parents=True)
            for name in ("libvulkan.1.dylib", "libMoltenVK.dylib"):
                (sdk / "lib" / name).write_bytes(b"fixture")
            manifest = sdk / "etc/vulkan/icd.d/MoltenVK_icd.json"
            manifest.parent.mkdir(parents=True)
            document = {"file_format_version":"1.0.0", "ICD":{"library_path":"old/path", "api_version":"1.3.0"}}
            manifest.write_text(json.dumps(document), encoding="utf-8")
            prefix = root / "output"
            result = subprocess.run(["cmake", f"-DCMAKE_INSTALL_PREFIX={prefix.as_posix()}",
                "-D_eve_otool=FALSE", "-D_eve_itool=FALSE", "-D_eve_codesign=FALSE",
                "-P", str(ROOT / "cmake/macosx_bundle_vulkan.cmake")],
                env=dict(os.environ, VULKAN_SDK=str(sdk)), capture_output=True,
                text=True, encoding="utf-8", check=False)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            installed = json.loads((prefix / "lib/MoltenVK_icd.json").read_text(encoding="utf-8"))
            self.assertEqual(installed["ICD"]["library_path"], "./libMoltenVK.dylib")
            self.assertEqual(installed["ICD"]["api_version"], "1.3.0")
            self.assertEqual(json.loads(manifest.read_text(encoding="utf-8")), document)
