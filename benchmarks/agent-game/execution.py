"""Run a frozen benchmark command under a host user's single transient systemd service."""

import argparse
import datetime
import hashlib
import json
import os
from pathlib import Path
import signal
import subprocess
import sys
import tempfile
import time

UNIT = "evengine-agent-game-execution.service"


def boot_id():
    return Path("/proc/sys/kernel/random/boot_id").read_text(encoding="ascii").strip()


def atomic_json(path, value):
    with tempfile.NamedTemporaryFile("w", dir=path.parent, encoding="utf-8", delete=False) as out:
        tmp = Path(out.name)
        try:
            json.dump(value, out, allow_nan=False, indent=2)
            out.write("\n")
            out.flush()
            os.fsync(out.fileno())
        except BaseException:
            tmp.unlink(missing_ok=True)
            raise
    try:
        os.replace(tmp, path)
    finally:
        tmp.unlink(missing_ok=True)


def usage(path, complete):
    # Codex reports at turn end. An interrupted final turn has unknown cost.
    if not complete:
        return None
    turns = []
    pending = False
    with path.open(encoding="utf-8") as stream:
        for line in stream:
            event = json.loads(line)
            if event.get("type") == "turn.started":
                if pending:
                    return None
                pending = True
            if event.get("type") == "turn.failed":
                return None
            if event.get("type") == "turn.completed":
                if not pending:
                    return None
                pending = False
                counts = event.get("usage")
                if not isinstance(counts, dict):
                    return None
                for key in ("input_tokens", "output_tokens"):
                    if type(counts.get(key)) is not int or counts[key] < 0:
                        return None
                cache = counts.get("cached_input_tokens")
                if cache is not None and (
                    type(cache) is not int or not 0 <= cache <= counts["input_tokens"]
                ):
                    return None
                turns.append(counts)
    if not turns or pending:
        return None
    result = {k: sum(t[k] for t in turns) for k in ("input_tokens", "output_tokens")}
    if all(t.get("cached_input_tokens") is not None for t in turns):
        result["cached_input_tokens"] = sum(t["cached_input_tokens"] for t in turns)
    return result


def load_bytes(data):
    spec = json.loads(data)
    keys = {"schema", "version", "phase", "wall_seconds", "argv", "cwd", "stdin"}
    if (
        not isinstance(spec, dict)
        or set(spec) != keys
        or spec["schema"] != "evengine.agent-game.command"
        or type(spec["version"]) is not int
        or spec["version"] != 1
    ):
        raise ValueError("unsupported command manifest")
    if (
        spec["phase"] not in ("prepare", "preflight", "create", "native", "grade")
        or not isinstance(spec["argv"], list)
        or not spec["argv"]
        or not all(isinstance(a, str) and a for a in spec["argv"])
    ):
        raise ValueError("invalid phase or argv")
    if type(spec["wall_seconds"]) is not int or spec["wall_seconds"] < 1:
        raise ValueError("invalid wall budget")
    if (
        not isinstance(spec["cwd"], str)
        or not spec["cwd"]
        or (spec["stdin"] is not None and not isinstance(spec["stdin"], str))
    ):
        raise ValueError("invalid cwd or stdin")
    return spec


def execute(spec, base, output, queued_ns, queued_boot, clock=boot_id):
    output.mkdir(exist_ok=False)
    start = time.monotonic_ns()
    boot = clock()
    receipt = dict(
        engine="evengine",
        phase=spec["phase"],
        status="running",
        started_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),
        start_boot=boot,
        started_monotonic_ns=start,
        queue_seconds=(start - queued_ns) / 1e9 if boot == queued_boot else None,
        invocation_id=os.environ.get("INVOCATION_ID"),
        supervisor_pid=os.getpid(),
        child_pid=None,
        exit_code=None,
        usage=None,
        wall_limit_seconds=spec["wall_seconds"],
    )
    atomic_json(output / "command.json", spec)
    atomic_json(output / "execution.json", receipt)
    stopped = False

    def interrupt(signum, frame):
        nonlocal stopped
        stopped = True

    previous = signal.signal(signal.SIGTERM, interrupt)
    try:
        with (
            (output / "stdout.jsonl").open("xb") as stdout,
            (output / "stderr.log").open("xb") as stderr,
            (
                (base / spec["stdin"]).open("rb")
                if spec["stdin"] is not None
                else open(os.devnull, "rb")
            ) as stdin,
        ):
            with subprocess.Popen(
                spec["argv"], cwd=base / spec["cwd"], stdin=stdin, stdout=stdout, stderr=stderr
            ) as child:
                receipt["child_pid"] = child.pid
                atomic_json(output / "execution.json", receipt)
                while (
                    child.poll() is None
                    and not stopped
                    and time.monotonic_ns() - start < spec["wall_seconds"] * 10**9
                ):
                    time.sleep(0.05)
                if stopped or child.poll() is None:
                    receipt["status"] = "interrupted" if stopped else "timeout"
                    child.terminate()
                    try:
                        child.wait(timeout=2)
                    except subprocess.TimeoutExpired:
                        child.kill()
                receipt["exit_code"] = child.wait()
                if stopped:
                    receipt["status"] = "interrupted"
                if receipt["status"] == "running":
                    receipt["status"] = "complete" if child.returncode == 0 else "failed"
    except OSError as error:
        receipt.update(status="infrastructure_failure", error=str(error))
    finally:
        signal.signal(signal.SIGTERM, previous)
    end = time.monotonic_ns()
    end_boot = clock()
    receipt["wall_seconds"] = (end - start) / 1e9 if boot == end_boot else None
    if spec["phase"] == "create":
        try:
            receipt["usage"] = usage(output / "stdout.jsonl", receipt["status"] == "complete")
        except (OSError, ValueError, TypeError, AttributeError):
            receipt["usage"] = None
    atomic_json(output / "execution.json", receipt)
    digest = hashlib.sha256((output / "execution.json").read_bytes()).hexdigest()
    atomic_json(
        output / "timing.json",
        dict(
            schema="evengine.agent-game.terminal-clock",
            version=1,
            execution_sha256=digest,
            start_boot=boot,
            end_boot=end_boot,
            start_ns=start,
            end_ns=end,
        ),
    )
    return 0 if receipt["status"] == "complete" else 1


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument(
        "--worker", nargs=3, metavar=("QUEUED_NS", "BOOT", "SPEC_SHA256"), help=argparse.SUPPRESS
    )
    args = parser.parse_args()
    command = args.command.resolve(strict=True)
    data = command.read_bytes()
    digest = hashlib.sha256(data).hexdigest()
    spec = load_bytes(data)
    output = args.output.absolute()
    if args.worker:
        if not os.environ.get("INVOCATION_ID") or digest != args.worker[2]:
            raise ValueError("worker requires a systemd service and unchanged command manifest")
        return execute(spec, command.parent, output, int(args.worker[0]), args.worker[1])
    # Fixed, user-manager-owned unit is held until its entire control group is drained.
    # Disconnecting the CLI leaves the bounded service visible via systemctl.
    queued = time.monotonic_ns()
    run = [
        "systemd-run",
        "--user",
        "--quiet",
        "--wait",
        "--collect",
        "--unit=" + UNIT,
        "--service-type=exec",
        "--property=KillMode=control-group",
        "--property=TimeoutStopSec=5s",
        f"--property=RuntimeMaxSec={spec['wall_seconds'] + 10}s",
        sys.executable,
        str(Path(__file__).resolve()),
        str(command),
        str(output),
        "--worker",
        str(queued),
        boot_id(),
        digest,
    ]
    return subprocess.run(run, check=False).returncode


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, ValueError) as error:
        raise SystemExit(str(error))
