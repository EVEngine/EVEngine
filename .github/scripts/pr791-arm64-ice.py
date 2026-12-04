"""Temporary native ARM64 compiler diagnosis; never a replacement for PR gates."""

import hashlib
import json
import os
from pathlib import Path
import re
import subprocess

from cpp_source import mask_cpp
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
    results = []

    def compile_variant(name: str, selected: list[str] | None = None, variant_text: str | None = None) -> dict:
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
        if variant_text is not None:
            variant_source = output / (name + ".cpp")
            variant_source.write_text(variant_text, encoding="utf-8")
            command, count = re.subn(r'(?i) (?:/c|-c) (?:"[^"]*"|\S+)\s*$', lambda _: ' -c "' + variant_source.as_posix() + '"', command)
            if count != 1:
                raise RuntimeError("expected exactly one compiler input")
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
        original_text = source.read_text(encoding="utf-8")
        masked = mask_cpp(original_text)

        method = re.search(r"Result<EvpackSignature>\s+sign\([^)]*\)\s+const\s+override\s*\{", masked)
        assert method is not None
        body_start = method.end() - 1
        body_end = method.end()
        depth = 1
        while depth:
            if masked[body_end] == "{":
                depth += 1
            elif masked[body_end] == "}":
                depth -= 1
            body_end += 1

        def replace_body(body: str) -> str:
            return original_text[:body_start + 1] + "\n" + body + "\n    " + original_text[body_end - 1:]

        class_start = original_text.index("class TestSigner final")
        class_end = original_text.index("};", body_end) + 2
        standalone = '#include "asset/Evpack.h"\nusing namespace eve;\nusing namespace eve::asset;\n' + original_text[class_start:class_end] + '\nstd::shared_ptr<EvpackSigner> pr791Signer() { return std::make_shared<TestSigner>(); }\n'
        compile_variant("standalone-signer", None, standalone)
        return_value = "return Result<EvpackSignature>::success(std::move(signature));"
        stages = [
            'return Result<EvpackSignature>::failure(Diagnostic::error(DiagnosticCode::CallbackFailure, "probe"));',
            "EvpackSignature signature;\n        " + return_value,
            'EvpackSignature signature;\n        signature.algorithm = "test-digest";\n        ' + return_value,
            'EvpackSignature signature;\n        signature.algorithm = "test-digest";\n        signature.keyId.fill(0x2a);\n        ' + return_value,
        ]
        for i, body in enumerate(stages):
            compile_variant("signer-stage-" + str(i), ["asset_evpack"], replace_body(body))

        assert original_text.count('EvpackSignature signature;') == original_text.count(return_value) == 1
        direct = original_text.replace('EvpackSignature signature;', 'EvpackSignature signature{"test-digest", {}, {}};')
        direct, count = re.subn(r'signature.algorithm\s*=\s*"test-digest";', '', direct)
        assert count == 1
        candidates = {
            "signature-direct": direct,
            "algorithm-owned": re.sub(r'signature.algorithm\s*=\s*"test-digest";', 'signature.algorithm = std::string("test-digest");', original_text),
            "algorithm-count": re.sub(r'signature.algorithm\s*=\s*"test-digest";', 'signature.algorithm.assign("test-digest", 11);', original_text),
            "result-copy": original_text.replace(return_value, "return Result<EvpackSignature>::success(signature);"),
            "result-named": original_text.replace(return_value, "auto result = Result<EvpackSignature>::success(std::move(signature));\n        return result;"),
            "result-fields": original_text.replace(return_value, "return Result<EvpackSignature>::success(EvpackSignature{std::move(signature.algorithm), signature.keyId, signature.bytes});"),
        }
        for name, text in candidates.items():
            assert text != original_text, name
            if compile_variant(name, ["asset_evpack"], text)["exit"] == 0:
                compile_variant(name + "-full", None, text)
        compile_variant("baseline-repeat")
    summary = {"schema": "evengine.pr791-arm64-compiler-diagnosis", "version": 1, "source_sha256": hashlib.sha256(source.read_bytes()).hexdigest(), "processor": os.environ.get("PROCESSOR_ARCHITECTURE"), "results": results}
    (output / "results.json").write_text(json.dumps(summary, indent=2), encoding="utf-8")
    return 0


if __name__ == "__main__":
    enable_utf8_stdio()
    raise SystemExit(main())
