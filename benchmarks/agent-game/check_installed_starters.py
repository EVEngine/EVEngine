"""Exercise ordinary input and cold restart in both installed SDK starters."""

import argparse
from contextlib import contextmanager
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools/scene-qc-agent"))
from scene_qc_agent.mcp_client import EvMcpClient, McpError


@contextmanager
def runtime(exe, project, log, port, *, reconnect=False):
    client = None
    config = {"engine": {"transport": "tcp", "host": "127.0.0.1", "port": port}}
    with log.open("wb") as stream:
        proc = subprocess.Popen(
            [exe, "run", "--debug", f"--mcp-port={port}"],
            cwd=project,
            stdin=subprocess.DEVNULL,
            stdout=stream,
            stderr=subprocess.STDOUT,
        )
        try:
            deadline = time.monotonic() + 45
            while time.monotonic() < deadline and proc.poll() is None:
                try:
                    client = EvMcpClient(config)
                    break
                except OSError:
                    time.sleep(0.1)
            if not client:
                raise RuntimeError(f"starter failed to open MCP; see {log}")
            client.initialize()

            def call(name, args):
                nonlocal client
                if client is None:
                    client = EvMcpClient(config)
                try:
                    return json.loads(client.call_tool(name, args))
                finally:
                    if reconnect:
                        client.close()
                        client = None

            if Path(call("eve_status", {})["gameRoot"]).resolve() != project.resolve():
                raise RuntimeError("connected to another project")
            yield call
        finally:
            if client:
                client.close()
            proc.terminate()
            try:
                proc.wait(timeout=10)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.wait()


def play(call, op, **fields):
    return call(
        "eve_play",
        {"request": {"op": op, "schemaId": "evengine.play-request", "schemaVersion": 1, **fields}},
    )


def run(exe, project, out, port):
    states = {}
    for phase in ("initial", "cold_restart"):
        with runtime(exe, project, out / f"{phase}.log", port) as call:
            status = play(call, "status")
            if status.get("contractId") != project.name or not status.get("contractLoaded"):
                raise ValueError(f"wrong Play contract: {status}")
            home = play(call, "observe", observation="station")["state"]
            if home != {"position": 0, "lit": False}:
                raise ValueError(f"{phase}: expected home, observed {home}")
            states[phase] = home
            if phase == "cold_restart":
                break
            key = {"op": "key", "key": "Right"}
            call("eve_input_batch", {"actions": [dict(key, down=True)]})
            deadline = time.monotonic() + 20
            while time.monotonic() < deadline:
                state = play(call, "observe", observation="station")["state"]
                if state == {"position": 1, "lit": True}:
                    break
                time.sleep(0.1)
            else:
                raise TimeoutError(f"Right did not activate the beacon: {state}")
            call("eve_input_batch", {"actions": [dict(key, down=False)]})
            states["beacon"] = state
            path = out / "beacon.png"
            deadline = time.monotonic() + 5
            while True:
                try:
                    capture = play(call, "capture", path=str(path))
                    break
                except McpError as error:
                    if "no presented frame yet" not in str(error) or time.monotonic() >= deadline:
                        raise
                    time.sleep(0.1)
            if capture.get("backend") != "engine-readback":
                raise ValueError(f"unexpected capture: {capture}")
            with Image.open(path) as image:
                image.load()
                if (
                    image.format != "PNG"
                    or image.convert("L").getextrema()[0] == image.convert("L").getextrema()[1]
                ):
                    raise ValueError("expected a nonuniform engine PNG")
    return states


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--port", type=int, default=17697)
    args = parser.parse_args()
    exe = (args.sdk / "bin/eve").resolve(strict=True)
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=False)
    results = {}
    with tempfile.TemporaryDirectory() as tmp:
        for name in ("agent-starter-2d", "agent-starter-3d"):
            project = Path(tmp).resolve() / name
            shutil.copytree(args.sdk / "share/eve/examples" / name, project)
            dest = output / name
            dest.mkdir()
            results[name] = run(exe, project, dest, args.port)
    with exe.open("rb") as f:
        digest = hashlib.file_digest(f, "sha256").hexdigest()
    report = dict(eve_sha256=digest, starters=results)
    (output / "report.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
