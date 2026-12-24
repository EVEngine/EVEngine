"""Failure propagation and concurrency contract for the source gate runner."""
import contextlib
import io
import os
import sys
import unittest
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import run_source_quality as runner


class RunnerTests(unittest.TestCase):
    def test_spawn_failure_still_reports_sibling_and_returns_failure(self):
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            code = runner.run_commands([
                ("missing", ["missing-source-quality-command-for-test"]),
                ("sibling", [sys.executable, "-c", "print('sibling completed')"]),
            ], 2)
        self.assertEqual(code, 1)
        self.assertIn("Could not start command", output.getvalue())
        self.assertIn("sibling completed", output.getvalue())

    def test_non_utf8_diagnostic_does_not_hide_child_failure(self):
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            code = runner.run_commands([("bytes", [sys.executable, "-c",
                "import sys;sys.stdout.buffer.write(b'bad: \\xff');raise SystemExit(9)"])], 1)
        self.assertEqual(code, 1)
        self.assertIn("exit 9", output.getvalue())
        self.assertIn("bad:", output.getvalue())

    def test_failure_does_not_skip_other_checks(self):
        commands = [("failure", [sys.executable, "-c", "raise SystemExit(3)"]),
                    ("success", [sys.executable, "-c", "print('completed sibling')"])]
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            self.assertEqual(runner.run_commands(commands, 2), 1)
        self.assertIn("completed sibling", output.getvalue())
        self.assertIn("exit 3", output.getvalue())

    def test_all_success(self):
        with contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(runner.run_commands([("ok", [sys.executable, "-c", "pass"])], 1), 0)

    def test_script_mode_has_no_native_source_gates(self):
        with patch.dict(os.environ, {"SOURCE_QUALITY_MODE": "scripts"}), \
             patch.object(sys, "argv", ["runner"]), \
             patch.object(runner, "run_commands", return_value=0) as execute:
            self.assertEqual(runner.main(), 0)
        names = [name for name, _ in execute.call_args.args[0]]
        self.assertIn("check/scripts", names)
        self.assertIn("test_source_quality_runner", names)
        self.assertNotIn("check/bindings", names)

    def test_commands_come_from_make_inventory(self):
        with patch.dict(os.environ, {"SOURCE_QUALITY_MODE": "full", "SOURCE_QUALITY_SCRIPT_TESTS": "true"}), \
             patch.object(sys, "argv", ["runner", "--base", "fixture-base"]), \
             patch.object(runner.subprocess, "check_output", return_value="check/custom\n"), \
             patch.object(runner, "run_commands", return_value=0) as execute:
            self.assertEqual(runner.main(), 0)
        commands, jobs = execute.call_args.args
        self.assertEqual(commands[0][0], "check/custom")
        self.assertEqual(commands[0][1][-2:], ["check/custom", "CI_BASE=fixture-base"])
        self.assertTrue(any(name == "test_source_quality_runner" for name, _ in commands))
        self.assertGreater(jobs, 0)
