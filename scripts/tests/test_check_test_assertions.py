"""The assertion runner probe must observe execution, not just registration."""

from contextlib import redirect_stdout
import io
from pathlib import Path
import subprocess
import sys
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import check_test_assertions as check


class AssertionProbeTests(unittest.TestCase):
    def test_execution_summary_is_required(self):
        names = ("singleEvaluation", "expectedInvariant", "checkFails", "comparisonFails",
                 "requireFails", "assertFails", "helperFails")
        for summary in ("1 0 0 0", "0 0 0 0", "2 0 0 0", "1 0 0 1", ""):
            with self.subTest(summary=summary):
                calls = [subprocess.CompletedProcess([], 0, "\n".join("assertionProbe." + n for n in names), "")]
                calls += [subprocess.CompletedProcess([], 0, "", "TEST CASE: " + summary + "\n") for _ in range(2)]
                calls += [subprocess.CompletedProcess([], 1, "Assertion Failed\n", "TEST CASE: 0 1 0 0\n") for _ in range(5)]
                with mock.patch.object(sys, "argv", ["check", "--runner", "fixture"]), \
                        mock.patch.object(check.subprocess, "run", side_effect=calls), \
                        redirect_stdout(io.StringIO()):
                    self.assertEqual(check.main(), 0 if summary == "1 0 0 0" else 1)


if __name__ == "__main__":
    unittest.main()
