#!/usr/bin/env python3
"""Capture through the engine's standard startup and owned frame readback."""

import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

from PIL import Image

import utf8_stdio

ROOT = Path(__file__).resolve().parents[1]
RUNTIME_ERROR = re.compile(
    r"frame error:|update error:|render error:|present error:|eve_init failed:|"
    r"main.nut failed:|failed to initialize:|\[crash\]", re.IGNORECASE)


def capture(game: Path, output: Path, engine: Path, *, frames: int = 180,
            wait_seconds: int = 15, setup: Path | None = None,
            keep_logs: bool = False) -> None:
    """Publish only a fresh, decoded PNG; reap only this invocation's child."""
    if frames < 1 or wait_seconds < 0:
        raise ValueError("frames must be positive and wait-seconds nonnegative")
    game, output, engine = game.resolve(), output.resolve(), engine.resolve()
    if not (game / "main.nut").is_file():
        raise ValueError(f"game has no main.nut: {game}")
    if not engine.is_file():
        raise ValueError(f"engine not found: {engine}")
    startup = (ROOT / "src/scripts/load.nut").read_text(encoding="utf-8")
    marker = "while (eve_frame()) {"
    if startup.count(marker) != 1:
        raise ValueError("standard load.nut must contain exactly one desktop frame loop")
    output.parent.mkdir(parents=True, exist_ok=True)
    # Same-volume candidate preserves the previous output on any failure.
    with tempfile.TemporaryDirectory(prefix=".eve-capture-", dir=output.parent) as temporary:
        work = Path(temporary)
        candidate = work / "frame.png"
        root = work / "root.nut"
        def quote(path: Path) -> str:
            return json.dumps(path.as_posix(), ensure_ascii=False)

        setup_literal = quote(setup.resolve()) if setup else '""'
        settings = (f"capture_path <- {quote(candidate)};\n"
                    f"capture_frame <- {frames};\ncapture_tries <- 30;\n"
                    f"capture_setup <- {setup_literal};\n")
        hook = quote(ROOT / "scripts/capture_root.nut")
        root.write_text(startup.replace(marker, settings + f"dofile({hook});\n" +
                                       marker + "\nif (capture_after_frame()) break;"),
                        encoding="utf-8")
        environment = dict(os.environ)
        environment["PATH"] = os.pathsep.join(
            (str(engine.parent), str(engine.parents[2]), environment.get("PATH", "")))
        log_path = work / "engine.log"
        try:
            with log_path.open("w", encoding="utf-8") as log:
                process = subprocess.Popen(
                    [str(engine), "run", "-r", str(root), str(game)], cwd=ROOT,
                    env=environment, stdout=log, stderr=subprocess.STDOUT,
                    creationflags=subprocess.CREATE_NO_WINDOW if os.name == "nt" else 0)
                try:
                    process.wait(timeout=max(30, 20 + frames / 30 + wait_seconds))
                finally:
                    if process.poll() is None:
                        process.kill()
                    process.wait()
            transcript = log_path.read_text(encoding="utf-8", errors="replace")
            expected = "CAPTURED " + candidate.as_posix()
            if (process.returncode != 0 or expected not in transcript or
                    "CAPTURE_FAILED" in transcript or RUNTIME_ERROR.search(transcript)):
                raise RuntimeError(f"engine frame capture failed (exit {process.returncode}):\n{transcript}")
            with Image.open(candidate) as frame:
                if frame.format != "PNG":
                    raise ValueError("engine capture is not a PNG")
                frame.load()
            candidate.replace(output)
        finally:
            if keep_logs and log_path.exists():
                # Keep a unique log without replacing any previous capture log.
                with tempfile.NamedTemporaryFile(prefix="eve-capture-", suffix=".log",
                                                 delete=False) as saved:
                    saved.write(log_path.read_bytes())
                print(f"[debug] log kept: {saved.name}")
    print(f"[capture] OK (engine frame): {output}")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument("--example")
    source.add_argument("--game", type=Path)
    parser.add_argument("--out", type=Path)
    parser.add_argument("--frames", type=int, default=180)
    parser.add_argument("--wait-seconds", type=int, default=15)
    parser.add_argument("--setup", type=Path)
    parser.add_argument("--keep-logs", action="store_true")
    default_engine = ROOT / ("build/win32-debug/src/engine/eve.exe" if os.name == "nt"
                             else "build/linux-debug/src/engine/eve")
    parser.add_argument("--eve", type=Path, default=os.environ.get("EVE", default_engine))
    args = parser.parse_args()
    game = args.game or ROOT / "examples" / args.example
    output = args.out or ROOT / "docs/images" / (game.name + ".png")
    try:
        capture(game, output, args.eve, frames=args.frames, wait_seconds=args.wait_seconds,
                setup=args.setup, keep_logs=args.keep_logs)
    except (OSError, ValueError, RuntimeError, subprocess.TimeoutExpired) as error:
        print(f"capture_example: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    utf8_stdio.enable_utf8_stdio()
    raise SystemExit(main())
