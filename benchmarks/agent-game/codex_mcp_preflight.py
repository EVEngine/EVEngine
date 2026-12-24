"""Exercise an installed SDK through the Codex app server's actual MCP client."""

import argparse
import asyncio
import hashlib
import json
import os
from pathlib import Path
import shutil
import signal
import tempfile


async def verify(codex, eve, project, log, catalog):
    server = "evengine_preflight"
    config = {
        "command": str(eve),
        "args": ["mcp", "--mcp-profile", "game-authoring"],
        "cwd": str(project),
        "required": True,
    }
    proc = await asyncio.create_subprocess_exec(
        codex,
        "app-server",
        "--stdio",
        cwd=project,
        stdin=asyncio.subprocess.PIPE,
        stdout=asyncio.subprocess.PIPE,
        stderr=log,
        start_new_session=True,
        limit=8 * 1024 * 1024,
    )
    seq = 0

    async def send(msg):
        proc.stdin.write((json.dumps(msg) + "\n").encode())
        await proc.stdin.drain()

    async def rpc(method, params):
        nonlocal seq
        seq += 1
        await send(dict(id=seq, method=method, params=params))
        while True:
            line = await proc.stdout.readline()
            if not line:
                raise RuntimeError(f"Codex exited during {method}")
            response = json.loads(line)
            if "method" in response and "id" in response:
                await send(
                    {
                        "id": response["id"],
                        "error": {"code": -32601, "message": "Unsupported client request"},
                    }
                )
            elif response.get("id") == seq:
                if "error" in response:
                    raise RuntimeError(f"{method}: {response['error']}")
                return response["result"]

    try:
        init = await rpc(
            "initialize",
            {
                "clientInfo": {"name": "evengine_sdk_preflight", "version": "1"},
                "capabilities": {"experimentalApi": True},
            },
        )
        await send({"method": "initialized"})
        thread = await rpc(
            "thread/start",
            {"cwd": str(project), "ephemeral": True, "config": {"mcp_servers": {server: config}}},
        )
        ident = thread["thread"]["id"]
        inventory = await rpc("mcpServerStatus/list", {"threadId": ident, "serverName": server})
        match = next((s for s in inventory["data"] if s["name"] == server), None)
        if match is None:
            raise RuntimeError("SDK MCP registration missing")
        names = set(match["tools"])
        if not {"eve_play", "eve_api_search", "eve_api_get"} <= names or "eve_eval" in names:
            raise RuntimeError(f"unexpected authoring tools: {sorted(names)}")

        async def call(tool, args, expect_error=False):
            result = await rpc(
                "mcpServer/tool/call",
                dict(threadId=ident, server=server, tool=tool, arguments=args),
            )
            if bool(result.get("isError")) != expect_error:
                raise RuntimeError(f"{tool}: unexpected error flag {result}")
            return json.loads(next(c["text"] for c in result["content"] if c["type"] == "text"))

        search = await call(
            "eve_api_search", {"query": "pressCount", "projection": "summary-v1", "limit": 2}
        )
        keys = {hit["key"] for hit in search.get("matches", [])}
        if len(keys) != 2 or {key.split("/")[0] for key in keys} != {"keyboard", "mouse"}:
            raise RuntimeError(f"missing input bindings: {search}")
        for key in sorted(keys):
            binding = await call("eve_api_get", {"key": key})
            contract = binding.get("contract", {})
            expected = dict(catalog[key])
            # The wire format expands optional semantic metadata omitted on disk.
            expected["semantics"] = {"schemaVersion": 1, "schema": None, **expected["semantics"]}
            if (
                not binding.get("ok")
                or contract != expected
                or contract.get("returnType") != "int"
            ):
                raise RuntimeError(f"installed catalog differs from MCP binding {key}: {binding}")
        request = dict(schemaId="evengine.play-request", schemaVersion=1, op="status")
        play = await call("eve_play", {"request": request})
        if play.get("op") != "status":
            raise RuntimeError(f"unexpected play status: {play}")
        bad = await call("eve_play", {"request": dict(request, op="step", count="invalid")}, True)
        if not bad.get("path"):
            raise RuntimeError(f"missing structured failure: {bad}")
        return dict(
            schema="evengine.codex-mcp-preflight",
            version=1,
            codex=init.get("userAgent"),
            tool_count=len(names),
            binding_keys=sorted(keys),
            play_operation=play["op"],
            invalid_step_path=bad["path"],
        )
    finally:
        if proc.returncode is None:
            proc.stdin.close()
            try:
                await asyncio.wait_for(proc.wait(), 3)
            except asyncio.TimeoutError:
                os.killpg(proc.pid, signal.SIGTERM)
                try:
                    await asyncio.wait_for(proc.wait(), 3)
                except asyncio.TimeoutError:
                    os.killpg(proc.pid, signal.SIGKILL)
                    await proc.wait()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--codex", default="codex")
    args = parser.parse_args()
    eve = (args.sdk / "bin/eve").resolve(strict=True)
    args.output.mkdir(parents=True, exist_ok=False)
    with tempfile.TemporaryDirectory() as temp, (args.output / "codex.log").open("wb") as log:
        project = Path(temp).resolve() / "station"
        shutil.copytree(args.sdk / "share/eve/examples/agent-starter-2d", project)
        installed = json.loads((args.sdk / "share/eve/ai/eve-api.json").read_text(encoding="utf-8"))
        catalog = {c["key"]: c for c in installed["contracts"]}
        result = asyncio.run(asyncio.wait_for(verify(args.codex, eve, project, log, catalog), 90))
    with eve.open("rb") as stream:
        result["eve_sha256"] = hashlib.file_digest(stream, "sha256").hexdigest()
    (args.output / "report.json").write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(result))


if __name__ == "__main__":
    main()
