"""Minimal newline JSON-RPC client for the EVEngine TCP MCP server."""

from __future__ import annotations

import json
import socket
import time
from typing import Any, Dict, Optional


class McpError(RuntimeError):
    pass


class McpClient:
    def __init__(self, host: str = "127.0.0.1", port: int = 7529, timeout_s: float = 30.0):
        self.host = host
        self.port = port
        self.timeout_s = timeout_s
        self._sock: Optional[socket.socket] = None
        self._buf = b""
        self._seq = 0

    def connect(self) -> None:
        self._sock = socket.create_connection((self.host, self.port), timeout=self.timeout_s)
        self._sock.settimeout(self.timeout_s)
        self._buf = b""
        self.call(
            "initialize",
            {
                "protocolVersion": "2025-06-18",
                "clientInfo": {"name": "whitebox-playtest", "version": "1.0"},
            },
        )
        self.send({"jsonrpc": "2.0", "method": "notifications/initialized"})

    def close(self) -> None:
        if self._sock:
            try:
                self._sock.close()
            finally:
                self._sock = None

    def __enter__(self) -> "McpClient":
        try:
            self.connect()
        except Exception:
            self.close()
            raise
        return self

    def __exit__(self, *exc: object) -> None:
        self.close()

    def send(self, obj: Dict[str, Any]) -> None:
        if not self._sock:
            raise McpError("not connected")
        self._sock.settimeout(self.timeout_s)
        self._sock.sendall((json.dumps(obj, ensure_ascii=False) + "\n").encode("utf-8"))

    def _recv(self, req_id: int) -> Dict[str, Any]:
        assert self._sock
        deadline = time.monotonic() + self.timeout_s
        while True:
            while b"\n" in self._buf:
                line, self._buf = self._buf.split(b"\n", 1)
                if not line.strip():
                    continue
                msg = json.loads(line.decode("utf-8"))
                if msg.get("id") == req_id:
                    return msg
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                raise TimeoutError("engine response deadline exceeded")
            self._sock.settimeout(remaining)
            chunk = self._sock.recv(65536)
            if not chunk:
                raise McpError("connection closed by engine")
            self._buf += chunk

    def call(self, method: str, params: Optional[Dict[str, Any]] = None) -> Dict[str, Any]:
        self._seq += 1
        req: Dict[str, Any] = {"jsonrpc": "2.0", "id": self._seq, "method": method}
        if params is not None:
            req["params"] = params
        self.send(req)
        response = self._recv(self._seq)
        if "error" in response:
            raise McpError(f"{method}: {response['error']}")
        return response

    def available_tools(self) -> set[str]:
        names: set[str] = set()
        params: Dict[str, Any] = {}
        while True:
            result = self.call("tools/list", params).get("result", {})
            names.update(tool["name"] for tool in result.get("tools", []))
            cursor = result.get("nextCursor")
            if not cursor:
                return names
            params = {"cursor": cursor}

    def tool(self, name: str, arguments: Optional[Dict[str, Any]] = None) -> Any:
        resp = self.call("tools/call", {"name": name, "arguments": arguments or {}})
        if resp.get("error"):
            raise McpError(f"{name}: {resp['error']}")
        result = resp.get("result") or {}
        texts = [
            c.get("text", "")
            for c in result.get("content", [])
            if isinstance(c, dict) and c.get("type") == "text"
        ]
        text = "\n".join(texts)
        if result.get("isError") or text.startswith("error:"):
            raise McpError(text)
        try:
            return json.loads(text)
        except json.JSONDecodeError:
            return text

    def poll_input_until_ready(self, batch_id: Optional[int] = None, timeout_s: float = 30.0) -> Dict[str, Any]:
        deadline = time.monotonic() + timeout_s
        args: Dict[str, Any] = {}
        if batch_id is not None:
            args["id"] = batch_id
        last: Dict[str, Any] = {}
        original_timeout = self.timeout_s
        try:
            while (remaining := deadline - time.monotonic()) > 0:
                self.timeout_s = min(original_timeout, remaining)
                last = self.tool("eve_input_poll", args)
                if not isinstance(last, dict):
                    raise McpError(f"invalid input receipt: {last}")
                if last.get("status") != "pending" or last.get("ok") is False:
                    return last
                args["id"] = last["id"]
                time.sleep(min(0.05, max(0, deadline - time.monotonic())))
        except TimeoutError as exc:
            raise McpError(f"input poll timed out for {args}: {last}") from exc
        finally:
            self.timeout_s = original_timeout
        raise McpError(f"input poll timed out for {args}: {last}")


if __name__ == "__main__":
    import argparse
    import sys

    parser = argparse.ArgumentParser(description="Return one final receipt from the running game.")
    parser.add_argument("--port", type=int, required=True)
    parser.add_argument("--timeout", type=float, default=15)
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument("--id", type=int, help="resume an existing input batch")
    source.add_argument("--batch", help="JSON input_batch arguments (use - for stdin)")
    args = parser.parse_args()
    if not 0 < args.timeout <= 300:
        parser.error("--timeout must be in (0, 300]")
    try:
        with McpClient(port=args.port, timeout_s=args.timeout) as client:
            receipt = (client.tool("eve_input_batch", json.loads(sys.stdin.read() if args.batch == "-" else args.batch))
                       if args.batch is not None else {"status": "pending", "id": args.id})
            if receipt.get("status") == "pending":
                receipt = client.poll_input_until_ready(receipt["id"], args.timeout)
        print(json.dumps(receipt, ensure_ascii=True))
        sys.exit(0 if receipt.get("ok") and receipt.get("gameplayResponse") != "notMatched" else 1)
    except (McpError, OSError, ValueError) as error:
        print(json.dumps({"ok": False, "error": str(error)}))
        sys.exit(1)
