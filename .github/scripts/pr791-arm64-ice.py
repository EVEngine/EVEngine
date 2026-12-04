"""Temporary native ARM64 compiler diagnosis; never a replacement for PR gates."""

import hashlib
import itertools
import json
import os
from pathlib import Path
import re
import subprocess

from utf8_stdio import enable_utf8_stdio

ROOT = Path(__file__).resolve().parents[2]


def main() -> int:
    build = ROOT / "build/win32-arm64"
    output = ROOT / "build/pr791-arm64-ice"
    output.mkdir(parents=True, exist_ok=True)
    database = json.loads((build / "compile_commands.json").read_text(encoding="utf-8"))
    entry = next(e for e in database if e["file"].replace("\\", "/").endswith("/unit/asset/asset_tests.cpp"))
    original = entry["command"]
    (output / "original-command.txt").write_text(original, encoding="utf-8")
    source = Path(entry["file"])
    origins = ["asset_dependency", "asset_diff", "asset_eva_archive", "asset_evpack", "asset_runtime_definition"]
    results = []

    def compile_variant(name: str, selected: list[str] | None = None) -> dict:
        command = original
        obj = (output / (name + ".obj")).as_posix()
        command, count = re.subn(r'(?i) /Fo(?:"[^"]*"|\S+)', lambda _: ' /Fo"' + obj + '"', command)
        if count != 1:
            raise RuntimeError("expected exactly one compiler object output")
        command = re.sub(r'(?i) /Fd(?:"[^"]*"|\S+)', lambda _: ' /Fd"' + output.as_posix() + '/"', command)
        if selected is not None:
            header = output / (name + ".h")
            header.write_text("#pragma once\n#define EVE_TEST_FILTER_ORIGINS 1\n" + "".join("#define EVE_TEST_ORIGIN_" + o + " 1\n" for o in selected), encoding="utf-8")
            replacement = ' /FI"' + header.as_posix() + '"'
            command, n = re.subn(r'(?i) /FI(?:"[^"]*"|\S+)', lambda _: replacement, command)
            if n == 0:
                command += replacement
        (output / (name + ".command.txt")).write_text(command, encoding="utf-8")
        proc = subprocess.run(command, shell=True, cwd=entry["directory"], capture_output=True, encoding="utf-8", errors="replace", timeout=180)
        log = proc.stdout + proc.stderr
        (output / (name + ".log")).write_text(log, encoding="utf-8")
        result = {"name": name, "origins": selected, "exit": proc.returncode, "c1001": "fatal error C1001" in log}
        results.append(result)
        print(json.dumps(result), flush=True)
        if proc.returncode:
            print("\n".join(line for line in log.splitlines() if "error" in line.lower())[:4000], flush=True)
        return result

    version = subprocess.run(["cl", "/Bv"], capture_output=True, encoding="utf-8", errors="replace")
    (output / "compiler-version.txt").write_text(version.stdout + version.stderr, encoding="utf-8")
    print(version.stdout + version.stderr, flush=True)
    baseline = compile_variant("baseline")
    if baseline["c1001"]:
        for origin in origins:
            compile_variant(origin, [origin])
        if not any(r["c1001"] for r in results[1:]):
            for pair in itertools.combinations(origins, 2):
                compile_variant("pair-" + "-".join(pair), list(pair))
        preprocess = original + ' /P /Fi"' + (output / "baseline.i").as_posix() + '"'
        proc = subprocess.run(preprocess, shell=True, cwd=entry["directory"], capture_output=True, encoding="utf-8", errors="replace", timeout=180)
        (output / "preprocess.log").write_text(proc.stdout + proc.stderr, encoding="utf-8")
    summary = {"schema": "evengine.pr791-arm64-compiler-diagnosis", "version": 1, "source_sha256": hashlib.sha256(source.read_bytes()).hexdigest(), "processor": os.environ.get("PROCESSOR_ARCHITECTURE"), "results": results}
    (output / "results.json").write_text(json.dumps(summary, indent=2), encoding="utf-8")
    return 0


if __name__ == "__main__":
    enable_utf8_stdio()
    raise SystemExit(main())
