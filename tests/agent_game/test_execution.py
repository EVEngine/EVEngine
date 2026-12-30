"""Lifecycle, usage, and optional live systemd user-manager tests."""

import importlib.util
import hashlib
import json
import os
from pathlib import Path
import signal
import subprocess
import sys
import tempfile
import time
import unittest

SOURCE = Path(__file__).resolve().parents[2] / "benchmarks/agent-game/execution.py"
SPEC = importlib.util.spec_from_file_location("execution", SOURCE)
runner = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(runner)


class ExecutionTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.out = self.root / "work"
        self.spec = dict(
            schema="evengine.agent-game.command",
            version=1,
            cwd=".",
            stdin=None,
            phase="create",
            wall_seconds=5,
            argv=[sys.executable, "-c", "pass"],
        )

    def execute(self):
        return runner.execute(
            self.spec, self.root, self.out, time.monotonic_ns(), "fixture", lambda: "fixture"
        )

    def test_worker_writes_digest_bound_terminal_clock_and_counts_completed_turns(self):
        turns = [
            {"type": "turn.started"},
            {
                "type": "turn.completed",
                "usage": {"input_tokens": 8, "cached_input_tokens": 3, "output_tokens": 1},
            },
        ] * 2
        self.spec["argv"][-1] = "print(" + repr("\n".join(map(json.dumps, turns))) + ")"
        self.assertEqual(self.execute(), 0)
        data = (self.out / "execution.json").read_bytes()
        meta = json.loads(data)
        self.assertEqual(
            meta["usage"], dict(input_tokens=16, cached_input_tokens=6, output_tokens=2)
        )
        clock = json.loads((self.out / "timing.json").read_bytes())
        self.assertEqual(clock["execution_sha256"], hashlib.sha256(data).hexdigest())
        self.assertGreater(clock["end_ns"], clock["start_ns"])
        with self.assertRaises(FileExistsError):
            self.execute()

    def test_timeout_reaps_child_and_does_not_invent_zero_usage(self):
        self.spec.update(wall_seconds=1, argv=[sys.executable, "-c", "import time; time.sleep(30)"])
        self.assertEqual(self.execute(), 1)
        meta = json.loads((self.out / "execution.json").read_bytes())
        self.assertEqual(meta["status"], "timeout")
        self.assertIsNone(meta["usage"])
        with self.assertRaises(ProcessLookupError):
            os.kill(meta["child_pid"], 0)

    def test_incomplete_stream_is_unknown(self):
        p = self.root / "events"
        p.write_text('{"type":"turn.started"}\n', encoding="utf-8")
        self.assertIsNone(runner.usage(p, True))

    @unittest.skipUnless(
        os.environ.get("EVE_TEST_SYSTEMD_USER") == "1",
        "requires a dedicated Linux systemd user manager",
    )
    def test_client_loss_keeps_unit_owned_until_control_group_is_stopped(self):
        # Only run with a dedicated user: the fixed unit is the real benchmark lock.
        self.spec.update(
            phase="native",
            wall_seconds=30,
            argv=[
                sys.executable,
                "-c",
                "import subprocess,sys,time; p=subprocess.Popen([sys.executable,'-c','import time;time.sleep(90)'], start_new_session=True);print(p.pid,flush=True);time.sleep(90)",
            ],
        )
        spec = self.root / "cmd.json"
        spec.write_text(json.dumps(self.spec), encoding="utf-8")
        cmd = [sys.executable, str(SOURCE), str(spec)]
        with subprocess.Popen(cmd + [str(self.out)], start_new_session=True) as client:
            deadline = time.monotonic() + 15
            events = self.out / "stdout.jsonl"
            while not events.exists() or not events.read_text(encoding="utf-8").strip():
                if client.poll() is not None or time.monotonic() > deadline:
                    self.fail("service did not start")
                time.sleep(0.05)
            grandchild = int(events.read_text(encoding="utf-8").strip())
            try:
                os.killpg(client.pid, signal.SIGKILL)
                client.wait(timeout=5)
                self.assertNotEqual(
                    subprocess.run(cmd + [str(self.root / "second")], check=False).returncode, 0
                )
                self.assertFalse((self.root / "second").exists())
            finally:
                subprocess.run(["systemctl", "--user", "stop", runner.UNIT], check=True)
            with self.assertRaises(ProcessLookupError):
                os.kill(grandchild, 0)
            self.assertEqual(
                json.loads((self.out / "execution.json").read_bytes())["status"], "interrupted"
            )
