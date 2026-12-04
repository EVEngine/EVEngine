#!/usr/bin/env python3
"""Check that critical return values produce compiler diagnostics.

This is a deliberately small compile-fail gate. It does not build the engine
or link a test binary, so it can run in the fast structural CI job. The
fixtures exercise the public Result, Squirrel Value conversion, Subscription,
and UUID parse contracts.
"""

from __future__ import annotations

import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import utf8_stdio


FIXTURES = {
    "result": r'''
#include "common/Result.h"

void discard_result() {
    EVE_PROBE eve::Result<void>::success();
}
''',
    "squirrel_value": r'''
#include "common/SquirrelBinding.h"

void discard_squirrel_value_conversion(HSQUIRRELVM vm) {
    EVE_PROBE eve::script::valueFromSquirrel(vm, -1);
}
''',
    "subscription": r'''
#include "common/Subscription.h"

void discard_subscription() {
    eve::Observer<int> observer;
    EVE_PROBE observer.subscribe([](const int&) {});
}
''',
    "identity": r'''
#include "common/Identity.h"

void discard_identity_parse() {
    EVE_PROBE eve::AssetGuid::parse("01020304-0506-0708-090a-0b0c0d0e0f10");
}
''',
    "scene_ownership": r'''
#include "scene/SceneHost.h"

void discard_scene_ownership() {
    EVE_PROBE eve::scene::SceneHost::createHost();
}
''',
}


def compiler_command() -> list[str] | None:
    requested = os.environ.get("CXX", "").strip()
    candidates = [requested] if requested else ["c++", "g++", "clang++"]
    for candidate in candidates:
        found = shutil.which(candidate)
        if found:
            return [found]
        if Path(candidate).exists():
            return [candidate]
    return None


def has_discard_diagnostic(source: Path, line: int, diagnostics: str) -> bool:
    """Require GCC or Clang's unused-result error at the expression under test."""
    location = re.escape(source.as_posix())
    failure = re.compile(
        rf"{location}:{line}:\d+: error: (?P<message>.*)\[-W(?:error=|error,\s*-W)?"
        r"unused-(?P<category>result|value)\]\s*",
        re.IGNORECASE if os.name == "nt" else 0,
    )
    # Clang on Windows may emit either path separator. Only normalize the
    # reported location, so an unrelated filename/message cannot act as proof.
    for row in diagnostics.splitlines():
        marker = row.find(": error:")
        if marker < 0:
            continue
        match = failure.fullmatch(row[:marker].replace("\\", "/") + row[marker:])
        if match and (match["category"] == "result" or "nodiscard" in match["message"].lower()):
            return True
    return False


def check_fixture(compiler: list[str], source_dir: Path, name: str, source: str) -> tuple[bool, str]:
    marker = "EVE_PROBE "
    line = source[:source.index(marker)].count("\n") + 1
    with tempfile.TemporaryDirectory(prefix="evengine-nodiscard-") as temp:
        source_path = Path(temp) / f"{name}.cpp"
        command = compiler + [
            "-std=c++20",
            "-Wall",
            "-Wextra",
            "-Werror=unused-result",
            "-Werror=unused-value",
            "-fsyntax-only",
            "-I",
            str(source_dir / "src" / "engine"),
            "-I",
            str(source_dir / "src" / "modules"),
            "-I",
            str(source_dir / "external" / "zeroerr" / "include"),
            "-I",
            str(source_dir / "external" / "ECS.hpp" / "src"),
            "-I",
            str(source_dir / "third-party" / "glm"),
            "-I",
            str(source_dir / "third-party" / "squirrel" / "include"),
            "-I",
            str(source_dir / "third-party" / "simplesquirrel" / "include"),
            str(source_path),
        ]
        options = dict(encoding="utf-8", errors="replace", capture_output=True, check=False)
        source_path.write_text(source.replace(marker, "(void)"), encoding="utf-8")
        control = subprocess.run(command, **options)
        if control.returncode != 0:
            return False, "positive control did not compile:\n" + control.stdout + control.stderr
        source_path.write_text(source.replace(marker, ""), encoding="utf-8")
        completed = subprocess.run(command, **options)
        diagnostics = completed.stdout + completed.stderr
        passed = completed.returncode != 0 and has_discard_diagnostic(source_path, line, diagnostics)
        return passed, diagnostics


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--source-dir", type=Path, default=Path(__file__).resolve().parents[1])
    args = parser.parse_args()
    source_dir = args.source_dir.resolve()
    compiler = compiler_command()
    if compiler is None:
        print(
            "warning: no C++ compiler found (c++/g++/clang++, or CXX); "
            "skipping nodiscard diagnostic gate",
            file=sys.stderr,
        )
        return 0

    failed = False
    for name, source in FIXTURES.items():
        passed, diagnostics = check_fixture(compiler, source_dir, name, source)
        if not passed:
            failed = True
            print(f"FAIL nodiscard fixture: {name}", file=sys.stderr)
            print(diagnostics, file=sys.stderr)
        else:
            print(f"nodiscard fixture OK: {name}")
    return 1 if failed else 0


if __name__ == "__main__":
    utf8_stdio.enable_utf8_stdio()
    raise SystemExit(main())
