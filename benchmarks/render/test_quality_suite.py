"""Controls for reference generation, missing frames and response checks."""
import importlib.util
import unittest
from pathlib import Path
from tempfile import TemporaryDirectory


@unittest.skipUnless(all(importlib.util.find_spec(mod) for mod in
                         ("flip_evaluator", "skimage", "mitsuba")), "optional quality dependencies")
class SuiteTests(unittest.TestCase):
    def test_floor_and_wall_control(self):
        import numpy as np
        from check_visibility import reference
        from cornell_reference import fixture
        from quality_metrics import floor_shadow, wall_control

        scene = fixture()
        labels, normals, xyz = reference(scene, surfaces=True)
        floor = labels == 3
        self.assertTrue(np.allclose(normals[floor, 1], 1))
        self.assertTrue(np.allclose(xyz[floor, 1], 0))
        shadow = floor_shadow(scene, xyz[floor], np.array([.6, 1., .65]))
        self.assertGreater(shadow.sum(), 0)
        self.assertLess(shadow.sum(), floor.sum())
        scene["groups"][5]["indices"] = []
        scene["groups"][6]["indices"] = []
        self.assertFalse(floor_shadow(scene, xyz[floor], np.array([.6, 1., .65])).any())
        patch, signal = wall_control(scene, xyz, labels, normals)
        self.assertTrue(patch.any())
        self.assertGreater(signal[:, 0].mean(), 1)
        self.assertLess(signal[:, 1].mean(), 0)

    def test_transfer_and_incomplete_capture(self):
        import numpy as np
        from quality_metrics import encode, linear, temporal

        codes = np.arange(256)
        np.testing.assert_array_equal(encode(linear(codes)), codes)
        with TemporaryDirectory() as tmp, self.assertRaises(FileNotFoundError):
            temporal(Path(tmp))

    def test_no_response_is_not_success(self):
        from quality_suite import review

        q = {"Q01": {"visibility": {"passed": True}}, "Q02": {"pixels_over_3": 0},
             "Q03": {"on": {"iou": 0}}, "Q04": {"metallic_mae": 0},
             "Q05": {"off": 0, "half": 0, "on": 0},
             "Q06": {"receiver_pixels_over_1": 0, "patch_native_rgb": [0, 0, 0]},
             "Q07": {"roughness_mae": 0, "view_change_mae": 0},
             "Q08": {"pan_raw_delta": 1, "pan_vs_raw": [0]}}
        self.assertEqual([k for k, v in review(q).items() if v], ["Q01", "Q02"])
