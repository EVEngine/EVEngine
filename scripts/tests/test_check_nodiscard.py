"""Regression tests for the compile-fail nodiscard gate."""

from contextlib import nullcontext
from pathlib import Path
import subprocess
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import check_nodiscard as gate
import utf8_stdio


class NoDiscardTest(unittest.TestCase):
    def test_diagnostic_must_be_the_unused_result_at_the_discard_site(self):
        path = Path("evengine-nodiscard-fixture/case.cpp")
        location = path.as_posix() + ":3:5:"
        for flag in ("[-Werror=unused-result]", "[-Werror,-Wunused-result]"):
            self.assertTrue(gate.has_discard_diagnostic(path, 3, f"{location} error: discarded value {flag}"))
        self.assertFalse(gate.has_discard_diagnostic(path, 4, f"{location} error: discarded value [-Werror=unused-result]"))
        self.assertFalse(gate.has_discard_diagnostic(path, 3, f"{location} fatal error: no header"))
        self.assertFalse(gate.has_discard_diagnostic(path, 3, "unknown argument: -Werror=unused-result"))
        self.assertTrue(
            gate.has_discard_diagnostic(path, 3, f"{location} error: nodiscard result [-Werror,-Wunused-value]")
        )
        self.assertFalse(
            gate.has_discard_diagnostic(path, 3, f"{location} error: unrelated expression [-Werror,-Wunused-value]")
        )

    def test_failed_positive_control_does_not_run_negative(self):
        missing = subprocess.CompletedProcess([], 1, "", "evengine-nodiscard-fixture/result.cpp:2: fatal error")
        compiler = patch.object(gate.subprocess, "run", return_value=missing)
        with (
            patch.object(gate.tempfile, "TemporaryDirectory", return_value=nullcontext("evengine-nodiscard-fixture")),
            patch.object(Path, "write_text") as write,
            compiler as run,
        ):
            accepted, details = gate.check_fixture(["compiler"], Path("source"), "result", gate.FIXTURES["result"])
        self.assertFalse(accepted)
        self.assertIn("positive control did not compile", details)
        self.assertIn("(void)eve::Result<void>::success();", write.call_args.args[0])
        run.assert_called_once()


if __name__ == "__main__":
    utf8_stdio.enable_utf8_stdio()
    unittest.main()
