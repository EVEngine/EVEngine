"""Launch an installed SDK game and verify an ordered JSON array of observed input batches."""
import argparse
import json
import os
from pathlib import Path
import re
import socket
import subprocess
import tempfile
import time

from input_receipt import McpClient, McpError


def write_json(path, data):
    temporary = path.with_suffix(".tmp")
    temporary.write_text(json.dumps(data, ensure_ascii=True, indent=2), encoding="utf-8")
    temporary.replace(path)


def verify_screenshot(path, width, height):
    try:
        from PIL import Image
    except ImportError as error:
        raise RuntimeError("PNG verification requires Pillow in the Python environment running verify_game.py") from error
    try:
        with Image.open(path, formats=["PNG"]) as image:
            if image.size != (width, height):
                raise ValueError(f"PNG dimensions {image.size} disagree with receipt {(width, height)}")
            image.verify()
        with Image.open(path, formats=["PNG"]) as image:
            image.load()
    except (OSError, ValueError, SyntaxError, Image.DecompressionBombError) as error:
        raise ValueError(f"invalid screenshot {path.name}: {error}") from error


def verify(project, batches, directory, port, timeout, exe):
    directory.mkdir(parents=True, exist_ok=True)
    run = Path(tempfile.mkdtemp(prefix="verify-", dir=directory)).resolve()
    log = run / "engine.log"
    report = {"schema": "eve.game-verification", "version": 1, "ok": False, "project": str(project),
              "phase": "preflight", "log": str(log), "manifest": str(run / "manifest.json"), "checks": []}
    proc = None
    client = None
    try:
        if not isinstance(batches, list) or not batches:
            raise ValueError("provide a nonempty array of observed input batches")
        for i, batch in enumerate(batches):
            if (not isinstance(batch, dict) or not isinstance(batch.get("observation"), str)
                    or not batch["observation"] or not isinstance(batch.get("expect"), dict) or not batch["expect"]
                    or not isinstance(batch.get("actions"), list) or not batch["actions"]):
                raise ValueError(f"batch {i + 1} requires actions, observation and expect")
            if batch.get("expectMode", "change") not in ("change", "sameEndpoints"):
                raise ValueError(f"batch {i + 1}: expectMode must be change or sameEndpoints")
        with socket.socket() as probe:
            probe.bind(("127.0.0.1", port))
            port = probe.getsockname()[1]
        report.update(port=port, phase="startup")
        with log.open("wb") as stream:
            proc = subprocess.Popen([exe, "run", "--debug", f"--mcp-port={port}"], cwd=project,
                                    stdin=subprocess.DEVNULL, stdout=stream, stderr=subprocess.STDOUT)
        report["pid"] = proc.pid
        deadline = time.monotonic() + timeout
        while proc.poll() is None:
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                raise TimeoutError("engine did not become ready before the startup deadline")
            client = McpClient(port=port, timeout_s=min(1, remaining))
            try:
                client.connect()
                status = client.tool("eve_status", {})
            except (OSError, McpError):
                client.close()
                time.sleep(0.05)
                continue
            if not isinstance(status, dict) or not status.get("gameRoot") or Path(status["gameRoot"]).resolve() != project:
                raise RuntimeError("connected engine reported another game root")
            break
        if proc.poll() is not None:
            raise RuntimeError("engine exited during startup")
        report["phase"] = "verification"
        client.timeout_s = timeout
        for i, batch in enumerate(batches, 1):
            png = run / f"{i}.png"
            check = {"index": i, "ok": False}
            report["checks"].append(check)
            args = dict(batch, capture=True, capturePath=str(png))
            mode = args.pop("expectMode", "change")
            expected_response = "matched" if mode == "change" else "alreadyMatched"
            check["expectMode"] = mode
            receipt = client.tool("eve_input_batch", args)
            if isinstance(receipt, dict) and receipt.get("status") == "pending":
                check["batchId"] = receipt["id"]
                receipt = client.poll_input_until_ready(receipt["id"], timeout)
            receipt_path = run / f"{i}.json"
            write_json(receipt_path, receipt)
            check["receipt"] = receipt_path.name
            if not isinstance(receipt, dict):
                raise ValueError(f"batch {i} returned an invalid receipt")
            check["gameplayResponse"] = receipt.get("gameplayResponse")
            frame = receipt.get("frameId")
            if (not receipt.get("ok") or receipt.get("gameplayResponse") != expected_response
                    or not receipt.get("captured") or not frame or frame != receipt.get("stateFrameId")):
                check.update({key: receipt[key] for key in ("before", "after", "expected", "injected", "frameId",
                                                           "stateFrameId", "hint") if key in receipt})
                raise ValueError(f"batch {i}: {receipt.get('error') or receipt.get('gameplayResponse')}; see receipt")
            verify_screenshot(png, receipt.get("width"), receipt.get("height"))
            check.update(ok=True, frameId=frame, screenshot=png.name)
            write_json(run / "manifest.json", report)
        report.update(ok=True, phase="complete")
    except (ValueError, OSError, RuntimeError, KeyError) as exc:
        report["error"] = str(exc)
        if proc is not None:
            report["exitCode"] = proc.poll()
        if log.exists():
            with log.open("rb") as lines:
                end = log.stat().st_size
                while lines.tell() < end:
                    line = lines.readline(min(65536, end - lines.tell())).decode("utf-8", errors="replace")
                    if re.search(r"\b(error|failed|fatal|exception|crash)\b", line, re.I):
                        report["firstDiagnostic"] = line.strip()[:1000]
                        break
    finally:
        if client:
            client.close()
        if proc is not None and proc.poll() is None:
            proc.terminate()
            try:
                proc.wait(timeout=3)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.wait()
        write_json(run / "manifest.json", report)
    return report


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("project", type=Path)
    parser.add_argument("plan", type=Path)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--port", type=int, default=0)
    parser.add_argument("--timeout", type=float, default=20)
    args = parser.parse_args()
    if not 0 < args.timeout <= 300 or not 0 <= args.port <= 65535:
        parser.error("invalid port or timeout")
    exe = Path(__file__).resolve().parents[3] / "bin" / ("eve.exe" if os.name == "nt" else "eve")
    try:
        result = verify(args.project.resolve(), json.loads(args.plan.read_text(encoding="utf-8")),
                        args.out, args.port, args.timeout, exe)
    except (ValueError, OSError) as error:
        result = {"ok": False, "error": str(error)}
    print(json.dumps(result, ensure_ascii=True))
    raise SystemExit(0 if result["ok"] else 1)
