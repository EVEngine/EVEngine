import importlib.util
import json
from pathlib import Path
import tempfile
import unittest

from PIL import Image


@unittest.skipUnless(all(importlib.util.find_spec(mod) for mod in
                         ("flip_evaluator", "skimage", "mitsuba")), "optional image quality dependencies")
class QualityTests(unittest.TestCase):
    def test_visibility(self):
        import numpy as np
        from check_visibility import check, reference
        from cornell_reference import fixture

        scene = fixture()
        labels = reference(scene)
        self.assertEqual(len(scene["groups"]), 8)
        rgb = np.stack(((labels & 1)*255, ((labels >> 1) & 1)*255, (labels >> 2)*127), axis=-1)
        self.assertTrue(check(scene, Image.fromarray(rgb))["passed"])
        rgb[labels == 6] = 0
        self.assertFalse(check(scene, Image.fromarray(rgb))["passed"])

    def test_cornell_visibility_gate(self):
        import numpy as np
        from check_visibility import reference
        from cornell_reference import fixture
        from run_cornell import compare

        scene = fixture()
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            image = folder / "evengine.png"
            ids = folder / "evengine_ids.png"
            Image.new("RGB", (384, 384), "red").save(image)
            Image.new("RGB", (384, 384)).save(ids)
            result = compare(scene, image, folder, "evengine")
            self.assertFalse(result["visibility"]["passed"])
            self.assertNotIn("ssim_rgb", result)
            self.assertFalse((folder / "flip.png").exists())
            labels = reference(scene)
            rgb = np.stack(((labels & 1)*255, ((labels >> 1) & 1)*255, (labels >> 2)*127), axis=-1)
            Image.fromarray(rgb).save(ids)
            result = compare(scene, image, folder, "evengine")
            self.assertTrue(result["visibility"]["passed"])
            self.assertEqual(result["ssim_rgb"], 1)

    def test_classic_quality(self):
        from quality_report import classic_report, measure
        from run_classic import digest

        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            im = Image.new("RGB", (32, 32), "red")
            for name in ("reference", "test"):
                folder = root / name
                (folder / "cornell").mkdir(parents=True)
                path = folder / "cornell/frame.png"
                im.save(path)
                frame = {"image": path.name, "sha256": digest(path)}
                report = {"status": "complete", "scenes": {"cornell": {"frames": {"ambient": frame}}}}
                if name == "test":
                    report["baseline_sha256"] = digest(root / "reference/results.json")
                (folder / "results.json").write_text(json.dumps(report))
            classic_report(folder, root / "reference")
            metrics = json.loads((folder / "quality.json").read_text())["scenes"]["cornell"]["frames"]["ambient"]
            self.assertAlmostEqual(metrics["ssim_rgb"], 1)
            self.assertAlmostEqual(metrics["flip_67ppd"], 0)
            self.assertIn("flip_frame.png", (folder / "index.html").read_text(encoding="utf-8"))
            diff = measure(im, Image.new("RGB", im.size, "green"), root / "diff.png")
            self.assertGreater(diff["flip_67ppd"], 0)
            self.assertLess(diff["ssim_rgb"], 1)
            with self.assertRaises(ValueError):
                measure(im, im.resize((16, 16)), root / "bad.png")
