"""Native SDK MCP supervision contract. Python is only the repository test driver."""

from __future__ import annotations

import json
import os
from pathlib import Path
import queue
import subprocess
import sys
import tempfile
import threading
import time
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import utf8_stdio  # noqa: E402


def call(ident, name, source=None):
    return {
        "jsonrpc": "2.0",
        "id": ident,
        "method": "tools/call",
        "params": {"name": name, "arguments": {} if source is None else {"source": source}},
    }


def text(response):
    return response["result"]["content"][0]["text"]


@unittest.skipUnless(os.environ.get("EVE_MCP_TEST_BIN"), "requires rebuilt or installed native eve")
class NativeSupervisorTests(unittest.TestCase):
    def setUp(self):
        self.root = tempfile.TemporaryDirectory(prefix="eve SDK test ")
        self.addCleanup(self.root.cleanup)
        env = dict(os.environ)
        env["PATH"] = ""  # No Python, node, shell helper or repository script is discoverable.
        self.process = subprocess.Popen(
            [
                os.environ["EVE_MCP_TEST_BIN"],
                "mcp",
                "--timeout-ms",
                "2000",
                "--root",
                self.root.name,
            ],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            text=True,
            encoding="utf-8",
            env=env,
            cwd=self.root.name,
        )
        self.responses = queue.Queue()

        def read():
            for line in self.process.stdout:
                self.responses.put(json.loads(line))
            self.responses.put(None)

        threading.Thread(target=read, daemon=True).start()
        self.addCleanup(self.stop)
        initialized = self.request(
            {
                "jsonrpc": "2.0",
                "id": 1,
                "method": "initialize",
                "params": {
                    "protocolVersion": "2025-06-18",
                    "capabilities": {},
                    "clientInfo": {"name": "native-sdk-test", "version": "1"},
                },
            }
        )
        self.assertIn("result", initialized)

    def stop(self):
        if self.process.poll() is None:
            self.process.terminate()
        self.process.wait(timeout=5)
        try:
            self.process.stdin.close()
        except BrokenPipeError:
            pass
        self.process.stdout.close()

    def request(self, request):
        self.process.stdin.write(json.dumps(request) + "\n")
        self.process.stdin.flush()
        while True:
            response = self.responses.get(timeout=10)
            self.assertIsNotNone(response, "native supervisor disconnected")
            if response.get("id") == request["id"]:
                return response

    def worker_pid(self):
        children = Path(f"/proc/{self.process.pid}/task/{self.process.pid}/children")
        if not children.exists():
            return None
        pids = children.read_text(encoding="utf-8").split()
        self.assertEqual(len(pids), 1)
        return int(pids[0])

    def assert_worker_reaped(self, pid):
        if pid is not None:
            self.assertFalse(Path(f"/proc/{pid}").exists(), "old VM process survived")

    def test_timeout_long_task_repeated_recovery_and_error_history(self):
        self.assertEqual(text(self.request(call(2, "eve_error_slice"))), "no prior error")
        supervisor_pid = self.process.pid
        for ident in (3, 6):
            worker = self.worker_pid()
            started = time.monotonic()
            timeout = self.request(
                call(ident, "eve_run_script", "lostState <- 123; while (true) {}")
            )
            self.assertTrue(timeout["result"]["isError"])
            diagnostic = json.loads(text(timeout))
            self.assertEqual(diagnostic["type"], "execution_timeout")
            self.assertEqual(diagnostic["vm_state"], "terminated")
            self.assert_worker_reaped(worker)
            self.assertEqual(diagnostic["budget_ms"], 2000)
            self.assertEqual(diagnostic["phase"], "request")
            self.assertLess(time.monotonic() - started, 5)
            self.assertEqual(text(self.request(call(ident + 1, "eve_error_slice"))), text(timeout))
            normal = self.request(
                call(
                    ident + 2,
                    "eve_run_script",
                    'if ("lostState" in getroottable()) throw "old VM reused"; '
                    "local sum=0; for(local i=0;i<1000000;i++) sum += i;",
                )
            )
            self.assertEqual(text(normal), "ok")
            self.assertEqual(self.process.pid, supervisor_pid)
        for ident, source, kind, message in [
            (10, 'throw "runtime-marker";', "runtime_error", "runtime-marker"),
            (14, "auditInvalid <- ;", "compile_error", "expression expected"),
            (18, "local broken = ;", "compile_error", "expression expected"),
            (22, 'throw "new-runtime";', "runtime_error", "new-runtime"),
        ]:
            failure = self.request(call(ident, "eve_run_script", source))
            self.assertTrue(failure["result"]["isError"])
            report = text(self.request(call(ident + 1, "eve_error_slice")))
            self.assertIn(kind, report)
            self.assertIn(message, report)
            self.assertIn("memory://mcp/snippet", report)
            self.assertIn("line: 1", report)
            if kind == "compile_error":
                self.assertNotIn("Stack:", report)
                self.assertNotIn("runtime-marker", report)
                self.assertIn("column:", report)
            self.assertEqual(
                text(self.request(call(ident + 2, "eve_run_script", "local fixed=1;"))), "ok"
            )
            self.assertEqual(text(self.request(call(ident + 3, "eve_error_slice"))), report)

    def test_play_batch_reports_all_invalid_children(self):
        base = {"schemaId": "evengine.play-request", "schemaVersion": 1}
        message = call(90, "eve_play")
        message["params"]["arguments"] = {"request": {
            **base, "op": "batch", "requests": [
                {**base, "op": "step", "count": 2},
                {**base, "op": "checkpoint", "mode": "restore"},
                {**base, "op": "step", "count": 0},
            ],
        }}
        response = self.request(message)
        self.assertTrue(response["result"]["isError"])
        errors = json.loads(text(response))["diagnostics"]
        self.assertEqual([item["path"] for item in errors], ["request.json", "request.count"])
        self.assertEqual([item["details"]["batchIndex"] for item in errors], ["1", "2"])
        for item in errors:
            self.assertEqual(item["details"]["phase"], "preflight")
            self.assertEqual(item["details"]["completedRequests"], "0")

    def test_play_execution_failure_reports_completed_prefix(self):
        base = {"schemaId": "evengine.play-request", "schemaVersion": 1}
        message = call(91, "eve_play")
        message["params"]["arguments"] = {"request": {
            **base, "op": "batch", "requests": [
                {**base, "op": "clock", "mode": "pause"},
                {**base, "op": "observe", "observation": "missing"},
                {**base, "op": "clock", "mode": "play"},
            ],
        }}
        response = self.request(message)
        self.assertTrue(response["result"]["isError"])
        details = json.loads(text(response))["diagnostics"][0]["details"]
        self.assertEqual(details["phase"], "execution")
        self.assertEqual(details["completedRequests"], "1")
        self.assertEqual(details["batchIndex"], "1")

    def test_input_preflight_collects_errors_before_injecting(self):
        message = call(71, "eve_input_batch")
        message["params"]["arguments"] = {"actions": [
            {"op": "key", "key": "A"}, 3, {"op": "mouse_button", "button": "typo"},
        ]}
        response = self.request(message)
        self.assertTrue(response["result"]["isError"])
        receipt = json.loads(text(response))
        self.assertEqual(receipt["injected"], 0)
        self.assertEqual([step["index"] for step in receipt["steps"] if "error" in step], [1, 2])

    def test_latest_input_poll_follows_newer_pending_batch(self):
        def submit(ident, frames):
            message = call(ident, "eve_input_batch")
            message["params"]["arguments"] = {"actions": [{"op": "wait", "frames": frames}]}
            return json.loads(text(self.request(message)))

        first = submit(72, 1)
        ready = json.loads(text(self.request(call(73, "eve_input_poll"))))
        self.assertEqual(ready["id"], first["id"])
        self.assertEqual(ready["status"], "ready")
        self.assertNotIn("eve_input_poll", ready.get("nextTools", []))
        second = submit(74, 10000)
        latest = json.loads(text(self.request(call(75, "eve_input_poll"))))
        self.assertEqual(latest["id"], second["id"])
        self.assertEqual(latest["status"], "pending")
        self.assertEqual(second["gameplayResponse"], "unobserved")

    def test_client_eof_exits_supervisor(self):
        worker = self.worker_pid()
        self.process.stdin.close()
        self.assertEqual(self.process.wait(timeout=5), 0)
        self.assert_worker_reaped(worker)

    @unittest.skipUnless(sys.platform.startswith("linux"), "Linux process lifetime check")
    def test_client_termination_reaps_worker(self):
        worker = self.worker_pid()
        self.process.terminate()
        self.process.wait(timeout=5)
        self.assert_worker_reaped(worker)


@unittest.skipUnless(os.environ.get("EVE_MCP_TEST_BIN"), "requires rebuilt or installed native eve")
class NativeStartupTests(unittest.TestCase):
    def test_missing_project_reported_in_initialize_reply(self):
        with tempfile.TemporaryDirectory() as root:
            missing = str(Path(root) / "missing-project")
            run = subprocess.run(
                [os.environ["EVE_MCP_TEST_BIN"], "mcp", "--root", missing],
                input='{"jsonrpc":"2.0","id":1,"method":"initialize","params":{}}\n',
                text=True, encoding="utf-8", capture_output=True, timeout=10, check=True,
            )
        diagnostic = json.loads(json.loads(run.stdout)["error"]["message"])
        self.assertEqual(diagnostic["phase"], "startup")
        self.assertIn(missing, diagnostic["message"])
        self.assertIn("Cannot chdir", diagnostic["message"])


if __name__ == "__main__":
    utf8_stdio.enable_utf8_stdio()
    unittest.main()
