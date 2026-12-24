import json
import socket
import sys
import tempfile
import threading
import unittest
from pathlib import Path
from unittest.mock import patch

from scene_qc_agent.cli import build_runtime
from scene_qc_agent.config import load_config
from scene_qc_agent.mcp_client import BridgeTransport, McpError, TcpTransport


class TransportTests(unittest.TestCase):
    def test_bridge_preserves_results_errors_and_notifications(self):
        with tempfile.TemporaryDirectory() as directory:
            script = Path(directory) / "bridge.py"
            script.write_text(
                "import json,sys\n"
                "for line in sys.stdin:\n"
                " p=json.loads(line)\n"
                " if 'id' not in p: continue\n"
                " result={'jsonrpc':'2.0','id':p['id']}\n"
                " result.update({'error':{'code':-1,'message':'rejected'}} if p['method']=='fail' else {'result':{'text':'场景'}})\n"
                " print(json.dumps(result),flush=True)\n",
                encoding="utf-8",
            )
            transport = BridgeTransport(sys.executable, str(script), "unused", 1, 3000)
            try:
                self.assertEqual(transport.send_recv({"method": "notifications/initialized"}), {})
                request = {"id": 17, "method": "ok"}
                response = transport.send_recv(request)
                self.assertEqual(response["result"]["text"], "场景")
                self.assertEqual(request["id"], 17)
                self.assertEqual(transport.send_recv({"id": 18, "method": "fail"})["error"]["code"], -1)
                process = transport._proc
            finally:
                transport.close()
            self.assertIsNotNone(process.poll())

    def test_tcp_split_utf8(self):
        left, right = socket.socketpair()
        transport = TcpTransport("unused", 1, 1000)
        transport._sock = left
        payload = (json.dumps({"id": 1, "result": "场景"}, ensure_ascii=False) + "\n").encode()
        split = payload.index("场".encode()) + 1

        def respond():
            right.recv(1024)
            right.sendall(payload[:split])
            right.sendall(payload[split:])
            right.close()

        worker = threading.Thread(target=respond)
        worker.start()
        try:
            self.assertEqual(transport.send_recv({"id": 1})["result"], "场景")
        finally:
            transport.close()
            worker.join()

    def test_failed_live_connection_never_becomes_simulation(self):
        with patch("scene_qc_agent.mcp_client.EvMcpClient") as client:
            client.return_value.initialize.side_effect = McpError("offline")
            with self.assertRaisesRegex(McpError, "offline"):
                build_runtime(load_config())
            client.return_value.close.assert_called_once()

    def test_configuration_does_not_alias_defaults_or_override(self):
        override = {"mcp_tools": {"camera_generate": {"args": {"targets": ["hero"]}}}}
        first = load_config(overrides=override)
        first.raw["mcp_tools"]["camera_generate"]["args"]["targets"].append("enemy")
        self.assertEqual(override["mcp_tools"]["camera_generate"]["args"]["targets"], ["hero"])
        first.raw["iteration"]["max_rounds"] = 100
        self.assertEqual(load_config().max_rounds, 3)
