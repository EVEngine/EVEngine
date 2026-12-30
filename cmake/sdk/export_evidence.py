"""Export named video windows with ffmpeg. Publish each output only after success."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import tempfile


def export(plan, only):
    report = {"schema": "eve.evidence-export", "version": 1, "ok": False, "completed": []}
    try:
        steps = json.loads(plan.read_text(encoding="utf-8"))
        if not isinstance(steps, list) or not steps:
            raise ValueError("expected a nonempty array of video exports")
        names = set()
        paths = set()
        for step in steps:
            if not isinstance(step, dict):
                raise ValueError("invalid export step")
            name, output, args = (step.get(key) for key in ("id", "output", "args"))
            if not isinstance(name, str) or not name or name in names:
                raise ValueError("each export needs a unique nonempty id")
            if not isinstance(output, str) or not Path(output).suffix:
                raise ValueError(f"{name}: output needs a filename extension")
            path = (plan.parent / output).resolve()
            if path in paths or path == plan:
                raise ValueError(f"{name}: conflicting output path")
            if not isinstance(args, list) or not args or not all(isinstance(arg, str) for arg in args):
                raise ValueError(f"{name}: args must be a nonempty ffmpeg argument array")
            names.add(name)
            paths.add(path)
        if only is not None and only not in names:
            raise ValueError(f"unknown step: {only}")
        for step in steps:
            name = step["id"]
            if only is not None and only != name:
                continue
            output = (plan.parent / step["output"]).resolve()
            report["step"] = name
            report["retry"] = ["--step", name]
            output.parent.mkdir(parents=True, exist_ok=True)
            with tempfile.NamedTemporaryFile(dir=output.parent, prefix=output.name + ".", suffix=".log",
                                             delete=False) as log:
                report["log"] = log.name
                with tempfile.TemporaryDirectory(dir=output.parent) as staging:
                    target = Path(staging) / output.name
                    child = subprocess.run(["ffmpeg", "-nostdin", "-hide_banner", "-loglevel", "error",
                                            *step["args"], str(target)], cwd=plan.parent,
                                           stdout=log, stderr=subprocess.STDOUT, check=False)
                    if child.returncode:
                        report["exitCode"] = child.returncode
                        log.flush()
                        log.seek(0)
                        diagnostic = next((line.strip() for line in log if line.strip()), b"")
                        raise ValueError(diagnostic[:1200].decode("utf-8", errors="replace") or "ffmpeg failed")
                    if not target.is_file() or not target.stat().st_size:
                        raise ValueError("ffmpeg produced no output")
                    os.replace(target, output)
            Path(report["log"]).unlink(missing_ok=True)
            report["completed"].append({"id": name, "path": str(output)})
            for key in ("step", "retry", "log"):
                report.pop(key)
        report["ok"] = True
    except (OSError, ValueError) as exc:
        report["error"] = str(exc)
    return report


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("plan", type=Path)
    parser.add_argument("--step")
    options = parser.parse_args()
    result = export(options.plan.resolve(), options.step)
    print(json.dumps(result, ensure_ascii=True))
    raise SystemExit(0 if result["ok"] else 1)
