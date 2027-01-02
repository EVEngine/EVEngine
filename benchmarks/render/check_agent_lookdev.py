"""Verify the shipped lookdev through a fresh native engine and its presented frame."""

import argparse
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time

from PIL import Image, ImageStat

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "scene-qc-agent"))
from scene_qc_agent.mcp_client import EvMcpClient, McpError


def inspect_frame(path):
    # Patch centers are frozen in pixels against the shipped 1280x720 composition.
    points = {
        "grey": (460, 344),
        "metal": (578, 371),
        "wood": (704, 389),
        "torso": (858, 392),
        "floor": (700, 513),
        "shadow": (797, 437),
    }
    with Image.open(path) as image:
        if image.size != (1280, 720):
            raise ValueError(f"unexpected lookdev resolution {image.size}")
        rgb = image.convert("RGB")
        colors = {
            name: ImageStat.Stat(rgb.crop((x - 3, y - 3, x + 4, y + 4))).median
            for name, (x, y) in points.items()
        }
    grey, metal, wood, torso, floor, shadow = colors.values()
    checks = {
        "neutral_grey": max(grey) - min(grey) < 25 and min(grey) > 40,
        "metal_darker_than_grey": sum(metal) + 45 < sum(grey),
        "warm_wood": wood[0] > wood[1] + 8 and wood[1] > wood[2] + 8,
        "cool_torso": torso[1] > torso[0] + 8 and torso[2] > torso[0] + 8,
        "shadow_darker_than_floor": sum(shadow) + 20 < sum(floor),
    }
    return {"patch_rgb": colors, "checks": checks}


def capture(exe, project, out, backend, port):
    client = None
    with (out / "engine.log").open("wb") as log:
        proc = subprocess.Popen(
            [exe, "run", "--debug", f"--mcp-port={port}"],
            cwd=project,
            stdin=subprocess.DEVNULL,
            stdout=log,
            stderr=subprocess.STDOUT,
        )
        try:
            deadline = time.monotonic() + 60
            while proc.poll() is None and time.monotonic() < deadline:
                try:
                    client = EvMcpClient(
                        {
                            "engine": {
                                "transport": "tcp",
                                "host": "127.0.0.1",
                                "port": port,
                                "connect_timeout_ms": 30000,
                            }
                        }
                    )
                    break
                except OSError:
                    time.sleep(0.1)
            if not client:
                raise RuntimeError("native engine did not open MCP")
            client.initialize()

            def call(name, args):
                return json.loads(client.call_tool(name, args))

            status = call("eve_status", {})
            if Path(status["gameRoot"]).resolve() != project.resolve():
                raise RuntimeError("MCP belongs to another project")
            caps = call("eve_frame_capture_capabilities", {})
            if caps.get("backend") != backend:
                raise ValueError(f"unexpected capture provider: {caps}")
            path = out / "presented.png"
            while time.monotonic() < deadline:
                try:
                    reply = call(
                        "eve_play",
                        {
                            "request": {
                                "schemaId": "evengine.play-request",
                                "schemaVersion": 1,
                                "op": "capture",
                                "path": str(path),
                            }
                        },
                    )
                except McpError as error:
                    if "no presented frame yet" not in str(error):
                        raise
                    time.sleep(0.1)
                    continue
                if reply.get("backend") == "engine-readback" and path.exists():
                    return {"backend": backend, "capture": reply, **inspect_frame(path)}
                time.sleep(0.1)
            raise TimeoutError("no presented frame was read back")
        finally:
            if client:
                client.close()
            proc.terminate()
            try:
                proc.wait(timeout=10)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.wait()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("eve", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--backend", choices=("vulkan", "webgpu"), required=True)
    parser.add_argument("--port", type=int, default=17693)
    args = parser.parse_args()
    out = args.output.resolve()
    out.mkdir(parents=True, exist_ok=False)
    with tempfile.TemporaryDirectory() as temp:
        project = Path(temp) / "agent-lookdev"
        shutil.copytree(ROOT / "examples" / "agent-lookdev", project)
        result = capture(args.eve.resolve(strict=True), project, out, args.backend, args.port)
    (out / "report.json").write_text(json.dumps(result, indent=2), encoding="utf-8")
    print(json.dumps(result, indent=2))
    raise SystemExit(0 if all(result["checks"].values()) else 1)
