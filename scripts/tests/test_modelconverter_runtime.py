import sys
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import Mock, patch

sys.path.insert(0, str(Path(__file__).parents[2] / "tools/modelconverter/python"))
from eve_blender_converter import runtime
from eve_blender_converter.job import Job


class ModelConverterRuntimeTests(unittest.TestCase):
    def test_invalid_params_do_not_silently_use_defaults(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "job.txt"
            for value in ("{broken", "[]", "null"):
                with self.subTest(value=value):
                    path.write_text("params=" + value, encoding="utf-8")
                    with self.assertRaises(ValueError):
                        Job.from_file(str(path))

    def test_cancelled_export_does_not_report_success(self):
        obj = Mock()
        bpy = SimpleNamespace(
            context=SimpleNamespace(
                scene=SimpleNamespace(objects=[obj]),
                view_layer=SimpleNamespace(objects=SimpleNamespace(active=None)),
            ),
            ops=SimpleNamespace(export_scene=SimpleNamespace(
                gltf=Mock(return_value={"CANCELLED"})
            )),
        )
        with tempfile.TemporaryDirectory() as directory:
            with self.assertRaisesRegex(runtime.ConverterError, "did not finish"):
                runtime._export(bpy, obj, str(Path(directory) / "out.glb"), "glb")

    def test_missing_blender_is_a_failed_result(self):
        with patch.object(runtime, "require_bpy", side_effect=runtime.ConverterError("missing bpy")):
            result = runtime.run(Job())
        self.assertFalse(result.ok)
        self.assertEqual(result.error, "missing bpy")


if __name__ == "__main__":
    unittest.main()
