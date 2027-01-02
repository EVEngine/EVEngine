"""Report compiler diagnostics for changed game scripts in one SDK language-server session."""

import argparse
import json
import os
from pathlib import Path
import subprocess
import sys


def frame(message):
    body = json.dumps({"jsonrpc": "2.0", **message}).encode("utf-8")
    return f"Content-Length: {len(body)}\r\n\r\n".encode("ascii") + body


def replies(data):
    offset = 0
    while offset < len(data):
        end = data.index(b"\r\n\r\n", offset)
        headers = dict(line.split(b": ", 1) for line in data[offset:end].splitlines())
        size = int(headers[b"Content-Length"])
        offset = end + 4
        if size <= 0 or size > len(data) - offset:
            raise ValueError("incomplete language-server reply")
        yield json.loads(data[offset:offset + size])
        offset += size


def check(args):
    root = args.root.resolve()
    requests = [{"id": 1, "method": "initialize", "params": {"rootUri": root.as_uri()}}]
    pending = {}
    failed = False
    for path in dict.fromkeys((root / path).resolve() for path in args.files):
        try:
            source = path.read_text(encoding="utf-8")
        except (OSError, UnicodeError) as exc:
            print(f"{path}: {exc}")
            failed = True
            continue
        uri = path.as_uri()
        pending[uri] = os.path.relpath(path, root) if path.is_relative_to(root) else str(path)
        requests.append({"method": "textDocument/didOpen", "params": {"textDocument": {
            "uri": uri, "languageId": "evescript", "version": 1, "text": source,
        }}})
    if not pending:
        return 1
    requests.extend([{"id": 2, "method": "shutdown"}, {"method": "exit"}])
    try:
        process = subprocess.run([args.eve, "language-server", "--root", root], cwd=root,
                                 input=b"".join(map(frame, requests)), stdout=subprocess.PIPE,
                                 timeout=args.timeout)
        for message in replies(process.stdout):
            if message.get("method") != "textDocument/publishDiagnostics":
                continue
            params = message["params"]
            path = pending.pop(params["uri"])
            for item in params["diagnostics"]:
                pos = item["range"]["start"]
                level = "error" if item["severity"] == 1 else "warning"
                print(f"{path}:{pos['line'] + 1}:{pos['character'] + 1}: {level} {item['code']} {item['message']}")
                if fix := item.get("data", {}).get("fix"):
                    print(f"  fix: {fix}")
                failed |= level == "error"
        if process.returncode:
            print(f"language-server exited with status {process.returncode}", file=sys.stderr)
            failed = True
    except (OSError, ValueError, KeyError, subprocess.TimeoutExpired) as exc:
        print(f"language-server check incomplete: {exc}", file=sys.stderr)
        failed = True
    if pending:
        print("No diagnostic response for: " + ", ".join(pending.values()), file=sys.stderr)
        failed = True
    return int(failed)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("files", nargs="+", type=Path, help="script paths relative to the project root")
    parser.add_argument("--root", type=Path, default=Path.cwd())
    parser.add_argument("--eve", type=Path, default=Path(__file__).resolve().parents[3] / "bin" /
                        ("eve.exe" if os.name == "nt" else "eve"))
    parser.add_argument("--timeout", type=int, default=60, help="maximum language-server seconds")
    options = parser.parse_args()
    options.eve = options.eve.resolve()
    raise SystemExit(check(options))
