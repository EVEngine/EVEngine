"""Enforce the repository's fail-fast assertion style for new test cases.

CHECK assertions continue execution, while REQUIRE/ASSERT stop at a failed
precondition. The current pinned zeroerr runner returns nonzero for both warning
and failure assertions; actual exit behavior is verified by check_test_assertions.
This source heuristic does not establish whether a test can fail or whether a
branch executes. It freezes existing CHECK-only cases and requires fail-fast
assertions for new cases, including recognized same-file helpers. Strict files
require every assertion to use the fail-fast style. Cases without assertions are
outside this check's scope. Baseline changes remain a separate reviewed action.
"""

from __future__ import annotations

import argparse
import json
import re
import sys
from collections.abc import Sequence
from pathlib import Path

import utf8_stdio
import test_levels
from cpp_source import mask_cpp as mask_non_code, mask_comments
from check_test_case_names import read_string_literal

BASELINE = Path("scripts/test_assert_level_baseline.json")
SOURCE_ROOT = Path("test")

# Files whose cases are the *evidence* for a contract, so every one of them must be able to
# fail. Add a file here only when all of its cases are evidence; a module's general coverage
# belongs in the baseline instead. `test/script_provider.cpp` earned its place when
# `ScriptProvider.failedBindIsRolledBack` asserted the documented rollback with `CHECK`s
# while the rollback never ran (plan doc 2026-09-19-...md 9.50/9.51).
STRICT_FILES: tuple[str, ...] = (
    "test/script_provider.cpp",
    "test/reload_script.cpp",
)

CASE_MACRO = re.compile(r"\b(TEST_CASE|TEST_CASE_FIXTURE|TEST_CASE_METHOD)\s*\(")
# Warning-level: execution continues after CHECK; the runner still fails the case.
WARN_ASSERT = re.compile(r"\bCHECK[A-Z_]*\s*\(")
# Failure-level: REQUIRE* -> ZEROERR_ERROR, ASSERT* -> ZEROERR_FATAL. The engine macros are
# zeroerr-backed as well (src/engine/common/Assert.h), so they fail the case too.
FAIL_ASSERT = re.compile(r"\b(REQUIRE[A-Z_]*|ASSERT[A-Z_]*|EV_ASSERT|EV_PARAM_CHECK)\s*\(")
# A function definition in the same file; its body is scanned for failure-level assertions.
FUNCTION_DEF = re.compile(
    r"(?:^|\n)[ \t]*(?:template\s*<[^;{}]*>\s*)?"
    r"(?:\[\[[^\]\n]*\]\]\s*)*"
    r"(?:static\s+|inline\s+|constexpr\s+|const\s+)*"
    r"[A-Za-z_][\w:<>,\s*&]*?[ \t*&]([A-Za-z_]\w*)\s*\([^;{}]*\)\s*"
    r"(?:const\s*)?(?:noexcept\s*)?\{"
)




def match_brace(masked: str, start: int) -> int:
    """Return the index of the `}` closing the body that starts at `start` (a `{`)."""
    depth = 0
    for i in range(start, len(masked)):
        if masked[i] == "{":
            depth += 1
        elif masked[i] == "}":
            depth -= 1
            if depth == 0:
                return i
    return -1


def failing_helpers(masked: str) -> list[str]:
    """Names of same-file functions whose body contains a failure-level assertion."""
    names: list[str] = []
    for match in FUNCTION_DEF.finditer(masked):
        open_brace = masked.find("{", match.end() - 1)
        close = match_brace(masked, open_brace)
        if close == -1:
            continue
        if FAIL_ASSERT.search(masked[open_brace : close + 1]):
            names.append(match.group(1))
    return names


def case_name(text: str, macro_end: int) -> str:
    """First string literal after the case macro, or `<unnamed>`."""
    tail = mask_comments(text[macro_end : macro_end + 400])
    literal = tail.find('"')
    return (read_string_literal(tail, literal) or "<unnamed>") if literal >= 0 else "<unnamed>"


def scan_file(path: Path, helpers: list[str]) -> list[tuple[int, str]]:
    """Return (line, case name) for every case whose assertions are all warning-level."""
    text = path.read_text(encoding="utf-8")
    masked = mask_non_code(text)
    offenders: list[tuple[int, str]] = []
    for match in CASE_MACRO.finditer(masked):
        body_start = masked.find("{", match.end())
        if body_start == -1:
            continue
        body_end = match_brace(masked, body_start)
        if body_end == -1:
            continue
        body = masked[body_start : body_end + 1]
        if not WARN_ASSERT.search(body) or FAIL_ASSERT.search(body):
            continue
        if any(re.search(rf"\b{re.escape(name)}\s*\(", body) for name in helpers):
            continue
        line = text.count("\n", 0, match.start()) + 1
        offenders.append((line, case_name(text, match.end())))
    return offenders


def scan(root: Path) -> list[str]:
    """Return sorted `relative/path|case name|occurrence` keys for every offender."""
    keys: list[str] = []
    for path in sorted(root.rglob("*.cpp")):
        masked = mask_non_code(path.read_text(encoding="utf-8"))
        offenders = scan_file(path, failing_helpers(masked))
        seen: dict[str, int] = {}
        for _, name in offenders:
            seen[name] = seen.get(name, 0) + 1
            keys.append(f"{path.as_posix()}|{name}|{seen[name]}")
    return sorted(keys)


def enclosing_case(masked: str, text: str, index: int) -> str:
    """Name of the case whose body contains `index` (the last one that does)."""
    name = "<outside any case>"
    for match in CASE_MACRO.finditer(masked):
        if match.start() > index:
            break
        body_start = masked.find("{", match.end())
        if body_start == -1:
            continue
        body_end = match_brace(masked, body_start)
        if body_end == -1 or body_end < index:
            continue
        name = case_name(text, match.end())
    return name


def strict_sources(name: str, *, strict_scope: bool = False) -> list[tuple[Path, str]]:
    """Resolve legacy evidence through source-owned relocation policy."""
    path = Path(name)
    if path.is_file():
        return [(path, path.read_text(encoding="utf-8"))]
    if path.parent != SOURCE_ROOT:
        return []
    resolved = []
    for target in sorted(SOURCE_ROOT.rglob("*.cpp")):
        text = target.read_text(encoding="utf-8")
        policy = test_levels.source_header_policy(text)
        if path.name not in policy.get("origins", []):
            continue
        if test_levels.origin_guard_ranges(text):
            section = test_levels.origin_source_sections(text, policy)[path.name]
        elif not strict_scope or len(policy.get("origins", [])) == 1:
            section = text
        else:
            # Merged sources retain each original responsibility's namespace after
            # removing selection macros. Inspect helpers as well as cases without
            # extending the strict contract to unrelated neighbouring responsibilities.
            masked = mask_non_code(text)
            namespace = "test_" + path.stem
            ranges = []
            for match in re.finditer(r"\bnamespace\s+" + re.escape(namespace) + r"\s*\{", masked):
                start = match.end() - 1
                end = match_brace(masked, start)
                if end < 0:
                    return []
                ranges.append((start, end + 1))
            if not ranges:
                return []
            section = test_levels.source_text_in_ranges(text, ranges)
        resolved.append((target, section))
    return resolved


def strict_violations(files: Sequence[str] = STRICT_FILES) -> list[str]:
    """Warning-level assertions in a file that has to be able to fail.

    Returns `path|case|line`, or `path|<missing>|0` when the file is gone, so the list
    cannot silently stop covering anything.
    """
    found: list[str] = []
    for name in files:
        sources = strict_sources(name, strict_scope=True)
        if not sources:
            found.append(f"{name}|<missing>|0")
            continue
        for path, text in sources:
            masked = mask_non_code(text)
            for match in WARN_ASSERT.finditer(masked):
                line = text.count("\n", 0, match.start()) + 1
                found.append(f"{path.as_posix()}|{enclosing_case(masked, text, match.start())}|{line}")
    return found


def relocated_baseline(sites: Sequence[str]) -> set[str]:
    """Move existing frozen identities through provenance without freezing new cases."""
    owners: dict[str, list[tuple[str, set[str]]]] = {}
    known: set[str] = set()
    for site in sites:
        source, name, occurrence = site.split("|")
        if source not in owners:
            owners[source] = []
            for path, text in strict_sources(source):
                masked = mask_non_code(text)
                names = {case_name(text, match.end()) for match in CASE_MACRO.finditer(masked)}
                owners[source].append((path.as_posix(), names))
        targets = [path for path, names in owners[source] if name in names]
        known.update(f"{path}|{name}|{occurrence}" for path in targets)
        if not targets:
            known.add(site)
    return known


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--write-baseline", action="store_true", help="record the current offenders"
    )
    parser.add_argument("--root", type=Path, default=SOURCE_ROOT, help="directory to scan")
    parser.add_argument("--list", action="store_true", help="print every offender with its line")
    args = parser.parse_args()

    found = scan(args.root)
    if args.write_baseline:
        BASELINE.write_text(
            json.dumps({"schema_version": 1, "sites": found}, indent=2, ensure_ascii=False) + "\n",
            encoding="utf-8",
        )
        print(f"warning-only test cases: wrote {len(found)} entries to {BASELINE}")
        return 0

    if args.list:
        for path in sorted(args.root.rglob("*.cpp")):
            masked = mask_non_code(path.read_text(encoding="utf-8"))
            for line, name in scan_file(path, failing_helpers(masked)):
                print(f"{path.as_posix()}:{line}: {name}")

    baseline = json.loads(BASELINE.read_text(encoding="utf-8"))["sites"]
    known = relocated_baseline(baseline)
    current = set(found)
    added = sorted(current - known)
    stale = sorted(known - current)
    strict = strict_violations()

    for key in added:
        print(f"NEW warning-only test case (add a REQUIRE for the decisive assertion): {key}")
    for key in strict:
        path, case, line = key.split("|")
        if case == "<missing>":
            print(f"must-fail evidence file is missing (update STRICT_FILES): {path}")
        else:
            print(
                f"warning-level assertion in a must-fail evidence file "
                f"({path}:{line}, {case}): use REQUIRE so the case can fail"
            )
    # Stale entries are informational, not failures: an entry goes stale when a case is
    # renamed, removed or made fail-able, and none of those needs re-review. Failing on them
    # would make every test rename touch this baseline. `--write-baseline` prunes them.
    for key in stale:
        print(f"note: baselined case changed or removed (pruned by --write-baseline): {key}")
    if added or strict:
        print(
            f"test assert level check: {len(added)} new warning-only cases, "
            f"{len(strict)} strict-file violations ({len(known)} baselined, {len(stale)} stale)"
        )
        return 1
    print(
        f"test assert level check OK: no new warning-only cases "
        f"({len(known)} baselined, {len(stale)} stale)"
    )
    return 0


if __name__ == "__main__":
    utf8_stdio.enable_utf8_stdio()
    sys.exit(main())
