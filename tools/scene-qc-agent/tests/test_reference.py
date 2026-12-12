"""Reference metrics and revision evidence must detect real failure cases."""
import json
import tempfile
import unittest
from unittest.mock import Mock, patch
from pathlib import Path

from PIL import Image

from scene_qc_agent.reference import ReferenceRefiner, checked, image_metrics


class TestReference(unittest.TestCase):
    def test_report_replace_failure_preserves_previous_report(self):
        from scene_qc_agent.report import write_report
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory) / "report.json"
            output.write_text("previous", encoding="utf-8")
            with patch("scene_qc_agent.report.os.replace", side_effect=OSError("disk failure")):
                with self.assertRaisesRegex(OSError, "disk failure"):
                    write_report(output, {"value": "new"})
            self.assertEqual(output.read_text(encoding="utf-8"), "previous")
            self.assertEqual(list(output.parent.iterdir()), [output])

    def test_failed_candidate_cannot_adopt_concurrent_writer_revision(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            reference = root / "ref.png"
            Image.new("RGB", (8, 8), (255, 0, 0)).save(reference)
            refiner = ReferenceRefiner(Mock(), reference, {"rgb": [255, 0, 0], "tolerance": 0}, root)
            refiner.capture = Mock(side_effect=[(reference, {}), RuntimeError("concurrent capture")])
            refiner.modify = Mock(side_effect=[{"revision": 1, "json": "saved"}, {"revision": 2}])
            refiner.info = Mock(return_value={"revision": 3})
            with self.assertRaisesRegex(RuntimeError, "Concurrent edit"):
                refiner.run([[{"action": "move", "target": "hero"}]])
            self.assertEqual(refiner.modify.call_count, 2)

    def test_mask_metrics_detect_shift_and_empty_image(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            a, b = Image.new("RGB", (8, 8)), Image.new("RGB", (8, 8))
            for x in range(2, 5):
                for y in range(2, 5):
                    a.putpixel((x, y), (255, 0, 0))
                    b.putpixel((x + 1, y), (255, 0, 0))
            a.save(root / "a.png")
            b.save(root / "b.png")
            mask = {"rgb": [255, 0, 0], "tolerance": 0}
            metrics = image_metrics(root / "a.png", root / "b.png", mask)
            self.assertAlmostEqual(metrics["silhouetteIou"], 0.5)
            self.assertAlmostEqual(metrics["centroidError"], 0.125)
            self.assertEqual(image_metrics(root / "a.png", root / "a.png", mask)["score"], 1)
            Image.new("RGB", (8, 8)).save(root / "empty.png")
            with self.assertRaises(ValueError):
                image_metrics(root / "empty.png", root / "empty.png", mask)

    def test_tool_failures_are_not_scores(self):
        for value in ({"ok": False}, {"error": "capture unavailable"}, "[]"):
            with self.assertRaises(RuntimeError):
                checked(value)

    def test_capture_refuses_concurrent_scene_revision(self):
        class Client:
            calls = 0

            def call_tool(self, name, arguments):
                self.calls += 1
                return json.dumps({"ok": True, "revision": self.calls, "frame": 1, "renderedRevision": 1})

        with tempfile.TemporaryDirectory() as directory:
            refiner = ReferenceRefiner(Client(), Path("reference.png"), {}, Path(directory))
            with self.assertRaisesRegex(RuntimeError, "Concurrent"):
                refiner.capture("candidate")

    def test_capture_waits_for_native_readback_frame(self):
        class Client:
            frame = 0
            captures = 0

            def call_tool(self, name, arguments):
                if name == "eve_scene_info":
                    self.frame += 1
                    return {"ok": True, "revision": 3, "frame": self.frame, "renderedRevision": 3}
                self.captures += 1
                if self.captures == 1:
                    return {"ok": False, "retryable": True, "reason": "no-presented-frame"}
                Image.new("RGB", (8, 8)).save(arguments["path"])
                return {"ok": True}

        with tempfile.TemporaryDirectory() as directory:
            client = Client()
            refiner = ReferenceRefiner(client, Path("reference.png"), {}, Path(directory))
            path, evidence = refiner.capture("candidate")
            self.assertTrue(path.is_file())
            self.assertEqual(client.captures, 2)
            self.assertEqual(evidence["revision"], 3)


if __name__ == "__main__":
    unittest.main()
