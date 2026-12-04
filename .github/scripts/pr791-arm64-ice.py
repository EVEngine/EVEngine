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

        old_loop = "for (std::size_t i = 0; i < 64; ++i) signature.bytes[i] = digest[i % 32] ^ 0x5a;"
        assert original_text.count(old_loop) == 1
        transform = "std::transform(digest.begin(), digest.end(), signature.bytes.begin(), [](std::uint8_t b) { return static_cast<std::uint8_t>(b ^ 0x5a); });"
        candidates = {
            "transform-copy": original_text.replace(old_loop, transform + "\n        std::copy_n(signature.bytes.begin(), digest.size(), signature.bytes.begin() + digest.size());"),
            "transform-twice": original_text.replace(old_loop, transform + "\n        std::transform(digest.begin(), digest.end(), signature.bytes.begin() + digest.size(), [](std::uint8_t b) { return static_cast<std::uint8_t>(b ^ 0x5a); });"),
            "encoded-two-halves": original_text.replace(old_loop, "for (std::size_t i = 0; i < 32; ++i) { const auto encoded = static_cast<std::uint8_t>(digest[i] ^ 0x5a); signature.bytes[i] = encoded; signature.bytes[i + 32] = encoded; }"),
            "generate-repeat": original_text.replace(old_loop, "std::generate(signature.bytes.begin(), signature.bytes.end(), [digest, index = std::size_t{0}]() mutable { return static_cast<std::uint8_t>(digest[index++ % digest.size()] ^ 0x5a); });"),
            "digest-snapshot": original_text.replace(old_loop, "std::array<std::uint8_t, 32> input{};\n        std::copy_n(digest.begin(), input.size(), input.begin());\n        for (std::size_t i = 0; i < 64; ++i) signature.bytes[i] = input[i % input.size()] ^ 0x5a;"),
            "checked-output": original_text.replace(old_loop, old_loop.replace("signature.bytes[i]", "signature.bytes.at(i)")),
            "bound-from-array": original_text.replace(old_loop, old_loop.replace("i < 64", "i < signature.bytes.size()").replace("i % 32", "i % digest.size()")),
        }
        candidates["index-uint32"] = original_text.replace(old_loop, old_loop.replace("std::size_t i", "std::uint32_t i"))
        candidates["index-int"] = original_text.replace(old_loop, old_loop.replace("std::size_t i", "int i"))
        candidates["reverse-fill"] = original_text.replace(old_loop, "for (std::size_t i = 64; i-- > 0;) signature.bytes[i] = digest[i % 32] ^ 0x5a;")
        helper = "std::array<std::uint8_t, 64> fixtureSignatureBytes(std::span<const std::uint8_t, 32> digest) { std::array<std::uint8_t, 64> bytes{}; for (std::size_t i = 0; i < bytes.size(); ++i) bytes[i] = digest[i % digest.size()] ^ 0x5a; return bytes; }\n"
        candidates["array-helper"] = original_text[:class_start] + helper + original_text[class_start:]
        candidates["array-helper"] = candidates["array-helper"].replace(old_loop, "signature.bytes = fixtureSignatureBytes(digest);")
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
