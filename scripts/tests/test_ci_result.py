import json
from concurrent.futures import ThreadPoolExecutor
import tempfile
import unittest
import threading
from pathlib import Path
from unittest.mock import patch

from scripts.ci_result import CIResult, FailureKind


class CIResultTest(unittest.TestCase):
    def test_concurrent_publishers_own_independent_candidates(self):
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "result.json"
            barrier = threading.Barrier(2)
            publication = threading.Lock()
            replace = Path.replace

            def publish(candidate, destination):
                barrier.wait(timeout=10)
                # Both candidates coexist; serialize only the OS rename because
                # Windows may reject simultaneous replacements with a sharing error.
                with publication:
                    return replace(candidate, destination)

            with patch.object(Path, "replace", publish), ThreadPoolExecutor(max_workers=2) as pool:
                futures = [pool.submit(CIResult.success(subject).write, path) for subject in ("first", "second")]
                for future in futures:
                    future.result()
            self.assertIn(json.loads(path.read_text(encoding="utf-8"))["subject"], ("first", "second"))
            self.assertEqual(list(path.parent.glob("*.tmp")), [])

    def test_failed_publish_preserves_old_result_and_cleans_candidate(self):
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "result.json"
            CIResult.success("old").write(path)
            with patch.object(Path, "replace", side_effect=OSError("injected")):
                with self.assertRaises(OSError):
                    CIResult.success("new").write(path)
            self.assertEqual(json.loads(path.read_text(encoding="utf-8"))["subject"], "old")
            self.assertEqual(list(path.parent.glob("*.tmp")), [])
            with self.assertRaises(ValueError):
                CIResult(ok=False, details={"value": float("nan")}).write(path)
            self.assertEqual(json.loads(path.read_text(encoding="utf-8"))["subject"], "old")

    def test_failure_has_stable_schema_and_kind(self):
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "nested" / "result.json"
            CIResult.failure(
                FailureKind.PARITY,
                "RENDER_MEAN_RGB_EXCEEDED",
                "scene",
                "mean RGB exceeded contract",
                {"expected": 0.1, "actual": 0.2},
            ).write(path)
            payload = json.loads(path.read_text(encoding="utf-8"))
            self.assertEqual(payload["schema"], "evengine.ci-result")
            self.assertEqual(payload["version"], 1)
            self.assertEqual(payload["kind"], "parity")
            self.assertEqual(payload["code"], "RENDER_MEAN_RGB_EXCEEDED")

    def test_success_has_no_failure_classification(self):
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "result.json"
            CIResult.success("render-parity").write(path)
            payload = json.loads(path.read_text(encoding="utf-8"))
            self.assertTrue(payload["ok"])
            self.assertIsNone(payload["kind"])
            self.assertIsNone(payload["code"])


if __name__ == "__main__":
    unittest.main()
