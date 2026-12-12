"""Exercise runner reports with deterministic child output and no GPU."""

import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import run_gameplay  # noqa: E402
import run_highpoly  # noqa: E402


class RunnerTests(unittest.TestCase):
    def test_gameplay_records_invalid_child_report(self):
        with tempfile.TemporaryDirectory() as temporary:
            output = Path(temporary)
            for payload, error in (
                ("[]", "schema"),
                ('{"schema":"evengine.gameplay-benchmark","version":1,"validation":"passed"}', "frames"),
            ):
                with self.subTest(payload=payload):
                    def fake_run(command, **options):
                        if command[0] == "git":
                            stdout = "fake-revision" if options.get("text") else b""
                        else:
                            stdout = f"GAMEPLAY_BENCHMARK_JSON={payload}\n"
                        return subprocess.CompletedProcess(command, 0, stdout)

                    with (
                        patch.object(
                            sys, "argv",
                            ["run_gameplay", sys.executable, "--output", str(output),
                             "--quick", "--repeats", "1", "--scenes", "static"],
                        ),
                        patch.object(run_gameplay.subprocess, "run", side_effect=fake_run),
                        self.assertRaises((RuntimeError, KeyError)),
                    ):
                        run_gameplay.main()
                    report = json.loads((output / "results.json").read_text(encoding="utf-8"))
                    self.assertEqual(report["status"], "failed")
                    self.assertIn(error, report["error"])
                    self.assertTrue((output / "static-64-4-1.log").is_file())

    def test_highpoly_rejects_invalid_measurements_and_keeps_quick_model_matrix(self):
        with tempfile.TemporaryDirectory() as temporary:
            output = Path(temporary)
            metrics = {
                "frames": 9, "meshTriangles": 1, "avgMs": 1, "p50Ms": 1, "p95Ms": 1,
                "avgFps": 1, "setupMs": 1, "gpuP50Ms": 0, "gpuP95Ms": 0,
            }
            rows = iter((dict(metrics, p95Ms=-1), dict(metrics, p95Ms=float("nan")), metrics))

            def fake_run(command, **options):
                stdout = "BENCHMARK_WINDOW_VISIBLE=0\nRENDER_BENCHMARK_JSON="
                stdout += json.dumps(next(rows)) + "\n"
                return subprocess.CompletedProcess(command, 0, stdout.encode("utf-8"), b"")

            with (
                patch.object(
                    sys, "argv",
                    ["run_highpoly", sys.executable, "--output", str(output),
                     "--quick", "--model", sys.executable, "--frames", "9"],
                ),
                patch.object(run_highpoly.platform, "system", return_value="test"),
                patch.object(run_highpoly.subprocess, "run", side_effect=fake_run),
            ):
                self.assertEqual(run_highpoly.main(), 1)
            report = json.loads((output / "results.json").read_text(encoding="utf-8"))
            self.assertEqual([row["status"] for row in report["cases"]], ["failed", "failed", "ok"])


if __name__ == "__main__":
    unittest.main()
