"""Check frozen synthetic type-error/correction pairs through an installed eve language-server."""

import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile


# Derived from the categories in TETRIS-01-cost-analysis. These are synthetic
# boundary cases. Each row includes concrete legal neighbours to catch false positives.
CASES = (
    ("int", "null", "0"), ("int", "true", "1"), ("int", "false", "2"),
    ("int", '"12"', "12"), ("int", "1.5", "1"),
    ("string", "null", '""'), ("string", "1", '"1"'), ("string", "0.5", '"0.5"'),
    ("string", "false", '"false"'), ("string", "true", '"true"'),
    ("bool", "null", "false"), ("bool", "0", "false"), ("bool", "1", "true"),
    ("bool", "1.5", "true"), ("bool", '"no"', "false"),
    ("float", "null", "0.0"), ("float", "true", "1.0"), ("float", "false", "0.0"),
    ("float", '"0.25"', "0.25"), ("float", '"1e2"', "100.0"),
)


def frame(message):
    body = json.dumps({"jsonrpc": "2.0", **message}).encode("utf-8")
    return f"Content-Length: {len(body)}\r\n\r\n".encode("ascii") + body


def messages(data):
    while data:
        header, data = data.split(b"\r\n\r\n", 1)
        size = int(dict(line.split(b": ", 1) for line in header.splitlines())[b"Content-Length"])
        yield json.loads(data[:size])
        data = data[size:]


def check(executable, root):
    requests = [{"id": 1, "method": "initialize", "params": {"rootUri": root.as_uri()}}]
    expected = {}
    samples = [
        (f"local sample: {kind} = {bad};", f"local sample: {kind} = {good};", "EVE2002", "Expected " + kind)
        for kind, bad, good in CASES
    ]
    # Minimized reproductions of the two lexical patterns described in the creation report.
    samples.extend([
        ("local sample = .5;", "local sample = 0.5;", "EVE2003", "leading zero"),
        ("local x = 0; if (x<-4) {}", "local x = 0; if (x < -4) {}", "EVE0001", "comparison"),
    ])
    for index, (bad, good, code, hint) in enumerate(samples):
        for label, source in (("invalid", bad), ("valid", good)):
            uri = (root / f"{label}-{index}.nut").as_uri()
            expected[uri] = label, code, hint
            requests.append({"method": "textDocument/didOpen", "params": {"textDocument": {
                "uri": uri, "languageId": "evescript", "version": 1,
                "text": f"// synthetic fixture\n{source}\n",
            }}})
    requests.extend([{"id": 2, "method": "shutdown"}, {"method": "exit"}])
    process = subprocess.run([executable, "language-server", "--root", root], cwd=root,
                             input=b"".join(map(frame, requests)), stdout=subprocess.PIPE,
                             check=True, timeout=60)
    for message in messages(process.stdout):
        if message.get("method") != "textDocument/publishDiagnostics":
            continue
        report = message["params"]
        uri = report["uri"]
        items = report["diagnostics"]
        label, code, hint = expected.pop(uri)
        if label == "valid" and items:
            raise ValueError(f"{uri}: unexpected diagnostics {items}")
        if label == "invalid" and not any(
            item["code"] == code and item["range"]["start"]["line"] == 1
            and hint in item.get("data", {}).get("fix", "") for item in items
        ):
            raise ValueError(f"{uri}: missing type diagnostic, position or repair hint: {items}")
    if expected:
        raise ValueError(f"missing reports: {sorted(expected)}")
    helper = Path(__file__).resolve().parents[2] / "cmake/sdk/check_scripts.py"
    command = [sys.executable, helper, "--eve", executable, "--root", root]
    files = ["first.nut", "second.nut"]
    for name, sample in zip(files, samples[-2:]):
        (root / name).write_text(sample[0], encoding="utf-8")
    batch = subprocess.run([*command, "missing.nut", *files], capture_output=True, text=True,
                           encoding="utf-8", timeout=75)
    if batch.returncode != 1 or "missing.nut" not in batch.stdout:
        raise ValueError(f"missing file was not reported: {batch}")
    for name, sample in zip(files, samples[-2:]):
        if f"{name}:1:" not in batch.stdout or sample[2] not in batch.stdout or sample[3] not in batch.stdout:
            raise ValueError(f"incomplete batch diagnostics: {batch.stdout} {batch.stderr}")
        (root / name).write_text(sample[1], encoding="utf-8")
    subprocess.run([*command, *files], check=True, timeout=75)
    print(f"passed {len(samples)} invalid and {len(samples)} valid source checks, plus batch repair")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("eve", type=Path)
    with tempfile.TemporaryDirectory() as temp:
        check(parser.parse_args().eve.resolve(strict=True), Path(temp).resolve())
