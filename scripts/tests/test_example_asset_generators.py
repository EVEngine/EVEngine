"""Offline regressions for example asset generation and probe admission."""

import contextlib
import importlib
import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))

import generate_resource_format_fixtures as resource_formats  # noqa: E402
import generate_water_showcase_materials as water  # noqa: E402


class ExampleAssetGeneratorsTests(unittest.TestCase):
    def test_building_module_import_does_not_write_and_main_uses_repository_root(self):
        with patch.object(Path, "mkdir", side_effect=AssertionError("import attempted to create a directory")):
            building = importlib.import_module("generate_building_starter_assets")
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory) / "repo"
            for example in ("building", "building-tilemap"):
                (root / "examples" / example).mkdir(parents=True)
            work = Path(directory) / "elsewhere"
            work.mkdir()
            with patch.object(building, "ROOT", root), contextlib.chdir(work):
                building.main()
            self.assertTrue((root / "examples/building/starter/pixel.png").is_file())
            self.assertTrue((root / "examples/building-tilemap/starter/catalog.nut").is_file())
            self.assertFalse((work / "examples").exists())

    def test_water_missing_scene_does_not_overwrite_previous_textures(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            old_texture = root / "examples/interactive-shallow-water/assets/sand.png"
            old_texture.parent.mkdir(parents=True)
            old_texture.write_bytes(b"previous texture")
            with patch.object(water, "ROOT", root), self.assertRaises(FileNotFoundError):
                water.main()
            self.assertEqual(old_texture.read_bytes(), b"previous texture")
            self.assertEqual(list(old_texture.parent.iterdir()), [old_texture])

    def test_resource_encoder_failure_preserves_previous_fixture_set(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory) / "fixtures"
            root.mkdir()
            accepted = {"pattern.png": b"accepted image", "manifest.json": b"accepted manifest"}
            for name, data in accepted.items():
                (root / name).write_bytes(data)
            error = subprocess.CalledProcessError(1, ["ffmpeg"])
            with patch.object(resource_formats, "ROOT", root), patch.object(
                resource_formats.subprocess, "run", side_effect=error
            ), self.assertRaises(subprocess.CalledProcessError):
                resource_formats.main()
            self.assertEqual({path.name: path.read_bytes() for path in root.iterdir()}, accepted)
            self.assertEqual(list(root.parent.iterdir()), [root])

    def test_resource_manifest_uses_only_current_outputs(self):
        def fake_encoder(command, *, cwd=None, **_kwargs):
            if command[-1] == "-version":
                return subprocess.CompletedProcess(command, 0, stdout="ffmpeg test encoder\n")
            (cwd / command[-1]).write_bytes(b"test encoded output")
            return subprocess.CompletedProcess(command, 0)

        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory) / "fixtures"
            root.mkdir()
            (root / "unrelated.png").write_bytes(b"leave me")
            with patch.object(resource_formats, "ROOT", root), patch.object(
                resource_formats.subprocess, "run", side_effect=fake_encoder
            ):
                resource_formats.main()
            manifest = json.loads((root / "manifest.json").read_text(encoding="utf-8"))
            self.assertEqual(len(manifest["sha256"]), 24)
            self.assertNotIn("unrelated.png", manifest["sha256"])
            self.assertEqual((root / "unrelated.png").read_bytes(), b"leave me")
            with Image.open(root / "pattern.png") as image:
                self.assertEqual(image.size, (5, 3))

    def test_kokoro_rejects_cpu_repeat_before_touching_inputs_or_work_directory(self):
        with tempfile.TemporaryDirectory() as directory:
            work = Path(directory) / "work"
            run = subprocess.run(
                [sys.executable, str(ROOT / "scripts/run_kokoro_onnx.py"),
                 "--model", "missing.onnx", "--voices", "missing.bin", "--tokens", "missing.txt",
                 "--probe", "missing-probe", "--work", str(work), "--repeat", "2"],
                capture_output=True, text=True, encoding="utf-8", check=False,
            )
            self.assertEqual(run.returncode, 2)
            self.assertIn("--repeat 2 requires --gpu", run.stderr)
            self.assertFalse(work.exists())
