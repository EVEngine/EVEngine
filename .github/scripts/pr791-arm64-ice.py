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

        for i, (_, _, label) in evpack:
            print("CASE", i, label, flush=True)
            result = compile_variant("case-" + str(i), ["asset_evpack"], selected_case(i))
            if result["c1001"]:
                a, b, _ = cases[i]
                for j, (x, y, label) in enumerate(subcases):
                    if a < x < y < b:
                        print("SUBCASE", j, label, flush=True)
                        compile_variant("subcase-" + str(j), ["asset_evpack"], selected_case(i, j))

        # Construction-only experiments preserve values, ordering and all assertions.
        old = 'build.variants  = {desktop("high"), desktop("medium")};'
        assert original_text.count(old) == 1
        variants = original_text.replace(old, 'build.variants.push_back(desktop("high"));\n    build.variants.push_back(desktop("medium"));')
        if compile_variant("variant-append", ["asset_evpack"], variants)["exit"] == 0:
            compile_variant("variant-append-full", None, variants)
        match = re.search(r"build\.chunks\s*=\s*\{", masked)
        assert match is not None
        start = match.end()
        depth = 1
        end = start
        while depth:
            if masked[end] == "{":
                depth += 1
            elif masked[end] == "}":
                depth -= 1
            end += 1
        elements = []
        item = start
        depth = 0
        for pos in range(start, end - 1):
            if masked[pos] in "{([":
                depth += 1
            elif masked[pos] in "})]":
                depth -= 1
            elif masked[pos] == "," and depth == 0:
                elements.append(original_text[item:pos].strip())
                item = pos + 1
        elements.append(original_text[item:end - 1].strip())
        assert len(elements) == 2 and original_text[end] == ";"
        chunks = original_text[:match.start()] + "\n    ".join("build.chunks.push_back(" + e + ");" for e in elements) + original_text[end + 1:]
        if compile_variant("chunk-append", ["asset_evpack"], chunks)["exit"] == 0:
            compile_variant("chunk-append-full", None, chunks)
        pattern = r"return Result<std::vector<std::uint8_t>>::success\(\{(bytes\.begin\(\).*?)\}\);"
        range_copy, count = re.subn(pattern, lambda m: "std::vector<std::uint8_t> copied(" + m[1] + ");\n        return Result<std::vector<std::uint8_t>>::success(std::move(copied));", original_text, flags=re.DOTALL)
        assert count == 1
        if compile_variant("named-range-copy", ["asset_evpack"], range_copy)["exit"] == 0:
            compile_variant("named-range-copy-full", None, range_copy)
        compile_variant("baseline-repeat")
    summary = {"schema": "evengine.pr791-arm64-compiler-diagnosis", "version": 1, "source_sha256": hashlib.sha256(source.read_bytes()).hexdigest(), "processor": os.environ.get("PROCESSOR_ARCHITECTURE"), "results": results}
    (output / "results.json").write_text(json.dumps(summary, indent=2), encoding="utf-8")
    return 0


if __name__ == "__main__":
    enable_utf8_stdio()
    raise SystemExit(main())
