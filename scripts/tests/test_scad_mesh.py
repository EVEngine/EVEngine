"""SCAD baking preserves accepted assets when a candidate mesh is invalid."""

import importlib.util
import io
from pathlib import Path
import sys
import tempfile
import types
import unittest
from unittest.mock import Mock, patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))
from scad_mesh import read_vertices, write_obj  # noqa: E402


class ScadMeshTests(unittest.TestCase):
    def test_coordinate_conversion_and_flat_normal(self):
        with tempfile.TemporaryDirectory() as directory:
            stl = Path(directory) / "mesh.stl"
            stl.write_text("solid mesh\nvertex 0 0 0\nvertex 1000 0 0\nvertex 0 1000 0\nendsolid\n", encoding="utf-8")
            vertices = read_vertices(stl)
            self.assertEqual(vertices, [(0, 0, 0), (1, 0, 0), (0, 0, -1)])
            obj = Path(directory) / "mesh.obj"
            write_obj(obj, vertices, "mesh.scad")
            text = obj.read_text(encoding="utf-8")
            normal = next(line.split()[1:] for line in text.splitlines() if line.startswith("vn "))
            self.assertEqual([float(value) for value in normal], [0, 1, 0])
            self.assertIn("f 1//1 2//1 3//1\n", text)

    def test_rejected_candidates_preserve_previous_file_and_remove_staging(self):
        valid = [(0, 0, 0), (1, 0, 0), (0, 1, 0)]
        with tempfile.TemporaryDirectory() as directory:
            obj = Path(directory) / "mesh.obj"
            obj.write_text("accepted", encoding="utf-8")
            for vertices in [[], valid[:2], valid + [(0, 0, 0)] * 3, [(float("nan"), 0, 0)] * 3]:
                with self.subTest(vertices=vertices), self.assertRaises(ValueError):
                    write_obj(obj, vertices, "mesh.scad")
                self.assertEqual(obj.read_text(encoding="utf-8"), "accepted")
                self.assertEqual(list(Path(directory).iterdir()), [obj])
            with patch("scad_mesh.os.replace", side_effect=OSError("publish denied")), self.assertRaises(OSError):
                write_obj(obj, valid, "mesh.scad")
            self.assertEqual(obj.read_text(encoding="utf-8"), "accepted")
            self.assertEqual(list(Path(directory).iterdir()), [obj])

    def test_nonfinite_stl_is_rejected(self):
        with tempfile.TemporaryDirectory() as directory:
            stl = Path(directory) / "mesh.stl"
            stl.write_text("vertex inf 0 0\nvertex 1 0 0\nvertex 0 1 0\n", encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "non-finite"):
                read_vertices(stl)

    def test_missing_tool_is_rejected_before_design_mutates_assets(self):
        for example in ["scad-mechanical", "scad-music-box", "scad-watermill"]:
            with self.subTest(example=example):
                spec = importlib.util.spec_from_file_location("bake_under_test", ROOT / "examples" / example / "tools/bake.py")
                module = importlib.util.module_from_spec(spec)
                original_path = sys.path[:]
                try:
                    spec.loader.exec_module(module)
                    design = types.ModuleType("design")
                    design.main = Mock()
                    with patch.dict(sys.modules, {"design": design}), patch.object(module.shutil, "which", return_value=None), patch.object(module.utf8_stdio, "enable_utf8_stdio"), patch("sys.stderr", new=io.StringIO()):
                        for args in [[], ["--from-design-only", "--eve", "eve"]]:
                            with self.assertRaises(SystemExit) as error:
                                module.main(args)
                            self.assertEqual(error.exception.code, 2)
                        design.main.assert_not_called()
                finally:
                    sys.path[:] = original_path
