import importlib.util
import json
import os
import sys
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch


SCRIPT = Path(__file__).resolve().parents[2] / "cmake/sdk/export_evidence.py"
SPEC = importlib.util.spec_from_file_location("export_evidence", SCRIPT)
exporter = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(exporter)


class ExportEvidenceTests(unittest.TestCase):
    def test_cli_exits_nonzero_with_one_json_receipt_if_encoder_missing(self):
        with tempfile.TemporaryDirectory() as tmp:
            plan = Path(tmp) / "plan.json"
            plan.write_text('[{"id":"boss","args":["-i","frames"],"output":"boss.mp4"}]', encoding="utf-8")
            result = subprocess.run([sys.executable, SCRIPT, plan], capture_output=True, encoding="utf-8",
                                    env={**os.environ, "PATH": tmp}, check=False)
            self.assertEqual(result.returncode, 1)
            receipt = json.loads(result.stdout)
            self.assertFalse(receipt["ok"])
            self.assertEqual(receipt["step"], "boss")
            self.assertTrue(receipt["error"])

    def test_failure_retains_previous_output_and_retry_runs_only_named_window(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            plan = root / "clips.json"
            plan.write_text(json.dumps([{"id": name, "args": ["-i", "frames"], "output": name + ".mp4"}
                                        for name in ("intro", "boss", "exit")]), encoding="utf-8")
            previous = root / "boss.mp4"
            previous.write_bytes(b"prior")
            calls = []

            def run(args, *, stdout, **kwargs):
                output = Path(args[-1])
                calls.append(output.name)
                output.write_bytes(b"partial")
                if len(calls) == 2:
                    stdout.write(b"incompatible frame rate options\n")
                    return subprocess.CompletedProcess(args, 8)
                return subprocess.CompletedProcess(args, 0)

            with patch.object(exporter.subprocess, "run", side_effect=run):
                failure = exporter.export(plan, None)
                self.assertFalse(failure["ok"])
                self.assertEqual(failure["exitCode"], 8)
                self.assertEqual(failure["error"], "incompatible frame rate options")
                self.assertEqual([entry["id"] for entry in failure["completed"]], ["intro"])
                self.assertEqual(previous.read_bytes(), b"prior")
                self.assertTrue(exporter.export(plan, failure["retry"][1])["ok"])
                self.assertEqual(calls, ["intro.mp4", "boss.mp4", "boss.mp4"])
