#!/usr/bin/env python3
"""Smoke-check tools/eve-mcp/server.js lifecycle helpers without spawning eve."""

from __future__ import annotations

import json
import os
import pathlib
import queue
import shutil
import socket
import subprocess
import sys
import tempfile
import threading
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))

import utf8_stdio  # noqa: E402

SERVER = ROOT / "tools" / "eve-mcp" / "server.js"


class EveMcpBridgeTests(unittest.TestCase):
    def test_server_documents_auto_start_and_filters(self) -> None:
        text = SERVER.read_text(encoding="utf-8")
        self.assertIn("EVE_MCP_AUTO_START", text)
        self.assertIn("EVE_MCP_EVE_BIN", text)
        self.assertIn("EVE_MCP_GAME", text)
        self.assertIn("EVE_MCP_TOOLSET", text)
        self.assertIn("EVE_MCP_SIDECAR", text)
        self.assertIn("EVE_MCP_SIDECAR_ARGS", text)
        self.assertIn("spawn(", text)
        self.assertIn("SIGTERM", text)
        # Keep the bridge dependency-free.
        self.assertNotIn("require('ws')", text)
        self.assertNotIn("require(\"ws\")", text)


SIDECAR_JS = r"""
const fs = require('fs');
const readline = require('readline');
const marker = process.env.SIDECAR_MARKER;
if (marker) fs.writeFileSync(marker, process.argv.slice(2).join('\n'));
const rl = readline.createInterface({ input: process.stdin });
rl.on('line', (line) => {
  const msg = JSON.parse(line);
  if (msg.id === undefined) return;
  let result = {};
  if (msg.method === 'initialize') {
    result = {
      protocolVersion: '2025-06-18',
      capabilities: { tools: {} },
      serverInfo: { name: 'side', version: '1' },
    };
  } else if (msg.method === 'tools/list') {
    const tools = [{ name: 'side_tool', inputSchema: { type: 'object' } }];
    if (process.env.SIDECAR_COLLIDE === '1') tools.unshift({ name: 'engine_tool' });
    result = { tools };
  } else if (msg.method === 'tools/call') {
    result = { side: true, name: msg.params && msg.params.name, args: process.argv.slice(2) };
  }
  process.stdout.write(JSON.stringify({ jsonrpc: '2.0', id: msg.id, result }) + '\n');
});
rl.on('close', () => process.exit(0));
"""


class _Engine(threading.Thread):
    def __init__(self) -> None:
        super().__init__(daemon=True)
        self.sock = socket.socket()
        self.sock.bind(("127.0.0.1", 0))
        self.sock.listen(1)
        self.port = self.sock.getsockname()[1]
        self.calls: list[str] = []

    def run(self) -> None:
        try:
            conn, _ = self.sock.accept()
        except OSError:
            return
        buf = b""
        try:
            while True:
                data = conn.recv(4096)
                if not data:
                    break
                buf += data
                while b"\n" in buf:
                    raw, buf = buf.split(b"\n", 1)
                    if not raw.strip():
                        continue
                    msg = json.loads(raw)
                    if "id" not in msg:
                        continue
                    method = msg.get("method")
                    if method == "tools/list":
                        result = {"tools": [{"name": "engine_tool"}]}
                    elif method == "tools/call":
                        name = (msg.get("params") or {}).get("name")
                        self.calls.append(name)
                        result = {"engine": True, "name": name}
                    else:
                        result = {"protocolVersion": "2025-06-18", "capabilities": {"tools": {}}}
                    body = json.dumps(
                        {"jsonrpc": "2.0", "id": msg["id"], "result": result},
                        separators=(",", ":"),
                    )
                    conn.sendall((body + "\n").encode())
        except OSError:
            return
        finally:
            conn.close()


class EveMcpSidecarTests(unittest.TestCase):
    def setUp(self) -> None:
        self.node = shutil.which("node")
        if not self.node:
            self.skipTest("node is not installed")
        self.tmp = tempfile.TemporaryDirectory()
        self.script = pathlib.Path(self.tmp.name) / "sidecar.js"
        self.script.write_text(SIDECAR_JS, encoding="utf-8")
        self.engine = _Engine()
        self.engine.start()

    def tearDown(self) -> None:
        if getattr(self, "tmp", None):
            self.tmp.cleanup()
        if getattr(self, "engine", None):
            self.engine.sock.close()

    def _env(self, **extra: str) -> dict[str, str]:
        env = {key: value for key, value in os.environ.items() if not key.startswith("EVE_MCP_")}
        env.update(
            EVE_MCP_HOST="127.0.0.1",
            EVE_MCP_PORT=str(self.engine.port),
            EVE_MCP_CONNECT_TIMEOUT_MS="2000",
        )
        env.update(extra)
        return env

    def _bridge(
        self, env: dict[str, str]
    ) -> tuple[subprocess.Popen[bytes], queue.Queue[bytes | None]]:
        proc = subprocess.Popen(
            [self.node, str(SERVER)],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            env=env,
        )
        lines: queue.Queue[bytes | None] = queue.Queue()

        def drain(stream, sink) -> None:
            try:
                for line in stream:
                    sink.put(line)
            except (OSError, ValueError):
                pass
            finally:
                sink.put(None)

        threading.Thread(target=drain, args=(proc.stdout, lines), daemon=True).start()
        threading.Thread(target=drain, args=(proc.stderr, queue.Queue()), daemon=True).start()
        self.addCleanup(self._stop, proc)
        return proc, lines

    def _stop(self, proc: subprocess.Popen[bytes]) -> None:
        if proc.poll() is None:
            if proc.stdin and not proc.stdin.closed:
                proc.stdin.close()
            try:
                proc.wait(timeout=3)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.wait(timeout=3)
        for stream in (proc.stdin, proc.stdout, proc.stderr):
            if stream and not stream.closed:
                stream.close()

    def _rpc(
        self,
        proc: subprocess.Popen[bytes],
        lines: queue.Queue[bytes | None],
        ident,
        method: str,
        params=None,
    ):
        message = {"jsonrpc": "2.0", "id": ident, "method": method}
        if params is not None:
            message["params"] = params
        assert proc.stdin is not None
        proc.stdin.write((json.dumps(message) + "\n").encode())
        proc.stdin.flush()
        raw = lines.get(timeout=8)
        self.assertIsNotNone(raw)
        response = json.loads(raw)
        self.assertEqual(response["id"], ident)
        self.assertNotIn("error", response)
        return response["result"]

    def test_sidecar_tools_are_merged_and_routed(self) -> None:
        marker = str(pathlib.Path(self.tmp.name) / "started")
        spaced = "C:/Program Files/km"
        env = self._env(
            EVE_MCP_SIDECAR=self.node,
            EVE_MCP_SIDECAR_ARGS=json.dumps([str(self.script), "--model", spaced]),
            SIDECAR_MARKER=marker,
        )
        proc, lines = self._bridge(env)
        init = {"protocolVersion": "2025-06-18", "capabilities": {}}
        self._rpc(proc, lines, "init", "initialize", init)
        proc.stdin.write(b'{"jsonrpc":"2.0","method":"notifications/initialized"}\n')
        proc.stdin.flush()
        listed = self._rpc(proc, lines, "list", "tools/list")
        names = [tool["name"] for tool in listed["tools"]]
        self.assertEqual(names, ["engine_tool", "side_tool"])
        side = self._rpc(proc, lines, "side", "tools/call", {"name": "side_tool", "arguments": {}})
        self.assertTrue(side["side"])
        self.assertIn(spaced, side["args"])
        self.assertEqual(self.engine.calls, [])
        engine = self._rpc(
            proc, lines, "engine", "tools/call", {"name": "engine_tool", "arguments": {}}
        )
        self.assertTrue(engine["engine"])
        self.assertEqual(self.engine.calls, ["engine_tool"])
        self.assertTrue(pathlib.Path(marker).is_file())

    def test_tool_filter_disables_sidecar(self) -> None:
        marker = str(pathlib.Path(self.tmp.name) / "started")
        env = self._env(
            EVE_MCP_SIDECAR=self.node,
            EVE_MCP_SIDECAR_ARGS=json.dumps([str(self.script)]),
            EVE_MCP_READONLY="1",
            SIDECAR_MARKER=marker,
        )
        proc, lines = self._bridge(env)
        init = {"protocolVersion": "2025-06-18", "capabilities": {}}
        self._rpc(proc, lines, "init", "initialize", init)
        listed = self._rpc(proc, lines, "list", "tools/list")
        self.assertEqual([tool["name"] for tool in listed["tools"]], ["engine_tool"])
        self.assertFalse(pathlib.Path(marker).exists())

    def test_sidecar_does_not_replace_engine_tool_names(self) -> None:
        env = self._env(
            EVE_MCP_SIDECAR=self.node,
            EVE_MCP_SIDECAR_ARGS=json.dumps([str(self.script)]),
            SIDECAR_COLLIDE="1",
        )
        proc, lines = self._bridge(env)
        init = {"protocolVersion": "2025-06-18", "capabilities": {}}
        self._rpc(proc, lines, "init", "initialize", init)
        listed = self._rpc(proc, lines, "list", "tools/list")
        names = [tool["name"] for tool in listed["tools"]]
        self.assertEqual(names, ["engine_tool", "side_tool"])
        engine = self._rpc(
            proc, lines, "engine", "tools/call", {"name": "engine_tool", "arguments": {}}
        )
        self.assertTrue(engine["engine"])
        self.assertNotIn("side", engine)


if __name__ == "__main__":
    utf8_stdio.enable_utf8_stdio()
    unittest.main()
