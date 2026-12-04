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

        def spans(macro: str, text: str = masked) -> list[tuple[int, int, str]]:
            found = []
            for match in re.finditer(r"\b" + macro + r"\s*\([^)]*\)\s*\{", text):
                depth = 1
                end = match.end()
                while depth:
                    if text[end] == "{":
                        depth += 1
                    elif text[end] == "}":
                        depth -= 1
                    end += 1
                found.append((match.start(), end, original_text[match.start():match.end() - 1].strip()))
            return found

        cases = spans("TEST_CASE")
        evpack = [(i, c) for i, c in enumerate(cases) if 'TEST_CASE("EVPACK ' in c[2]]
        subcases = spans("SUB_CASE")

        def selected_case(case_index: int, subcase_index: int | None = None) -> str:
            omitted = [(a, b) for i, (a, b, _) in enumerate(cases) if i != case_index]
            if subcase_index is not None:
                a, b, _ = cases[case_index]
                omitted += [(x, y) for i, (x, y, _) in enumerate(subcases) if a < x < y < b and i != subcase_index]
            text = original_text
            for a, b in sorted(omitted, reverse=True):
                text = text[:a] + re.sub(r"[^\n]", " ", text[a:b]) + text[b:]
            return text

        case_index = next(i for i, c in evpack if "compressed content and signature contract" in c[2])
        subcase_index = next(i for i, c in enumerate(subcases) if "signature policy separates" in c[2])
        sub_start, sub_end, _ = subcases[subcase_index]
        body_start = masked.index("{", sub_start)
        body_end = sub_end - 1
        isolated = selected_case(case_index, subcase_index)
        ends = []
        depth = []
        for pos in range(body_start + 1, body_end):
            if masked[pos] in "({[":
                depth.append(masked[pos])
            elif masked[pos] in ")}]":
                depth.pop()
            elif masked[pos] == ";" and not depth:
                ends.append(pos + 1)
        previous = body_start + 1
        for i, end in enumerate(ends):
            print("PREFIX", i + 1, original_text[previous:end].strip()[:240], flush=True)
            prefix = isolated[:end] + re.sub(r"[^\n]", " ", isolated[end:body_end]) + isolated[body_end:]
            compile_variant("prefix-" + str(i + 1), ["asset_evpack"], prefix)
            previous = end

        verifier = "std::make_shared<TestVerifier>()"
        signer = "std::make_shared<TestSigner>()"
        ranged = "std::make_shared<CountingRangeSource>(signedBytes.value())"
        assert original_text.count(verifier) == original_text.count(signer) == original_text.count(ranged) == 1
        candidates = {
            "verifier-owned": original_text.replace(verifier, "std::shared_ptr<TestVerifier>(std::make_unique<TestVerifier>())"),
            "signer-owned": original_text.replace(signer, "std::shared_ptr<TestSigner>(std::make_unique<TestSigner>())"),
            "range-owned": original_text.replace(ranged, "std::shared_ptr<CountingRangeSource>(std::make_unique<CountingRangeSource>(signedBytes.value()))"),
            "trust-named": original_text.replace("EvpackTrust trust{EvpackSignaturePolicy::RequireTrustedSignature, " + verifier + "};", "auto verifier = " + verifier + ";\n        EvpackTrust trust{EvpackSignaturePolicy::RequireTrustedSignature, std::move(verifier)};"),
            "signature-named": original_text.replace("REQUIRE(trusted.value().signature().has_value());", "const auto& signature = trusted.value().signature();\n        REQUIRE(signature.has_value());").replace("CHECK_EQ(trusted.value().signature()->algorithm,", "CHECK_EQ(signature->algorithm,"),
            "range-copy-named": re.sub(r"auto source\s*=\s*std::make_shared<CountingRangeSource>\(signedBytes.value\(\)\);", "auto copiedBytes = signedBytes.value();\n        auto source = std::make_shared<CountingRangeSource>(std::move(copiedBytes));", original_text),
        }
        pattern = r"!std::all_of\(signature\.keyId\.begin\(\), signature\.keyId\.end\(\),\s*\[\]\(std::uint8_t value\) \{ return value == 0x2a; \}\)"
        candidates["verifier-key-loop"], count = re.subn(pattern, "![&signature]() { for (std::uint8_t value : signature.keyId) { if (value != 0x2a) return false; } return true; }()", original_text)
        assert count == 1
        old_loop = "for (std::size_t i = 0; i < 64; ++i) signature.bytes[i] = digest[i % 32] ^ 0x5a;"
        assert original_text.count(old_loop) == 1
        candidates["signer-two-halves"] = original_text.replace(old_loop, "for (std::size_t i = 0; i < 32; ++i) { signature.bytes[i] = digest[i] ^ 0x5a; signature.bytes[i + 32] = digest[i] ^ 0x5a; }")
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
