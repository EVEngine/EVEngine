#!/usr/bin/env python3
"""Audit all declared modules against canonical test ownership and references.

This is an evidence inventory, not line/branch coverage. A host test referencing
a satellite is recorded separately from that satellite owning local rule tests.
"""

from __future__ import annotations

import argparse
from collections import Counter
from pathlib import Path
import re
import sys

import check_module_manifest
from cpp_source import LEXEME, literal_includes
import test_levels
import utf8_stdio

ROOT = Path(__file__).resolve().parents[1]


def source_line_count(text: str) -> int:
    """Preserve code-size limits when catalogue metadata moves into leading comments."""
    removed = 0
    position = 0
    while position < len(text):
        whitespace = re.match(r"\s*", text[position:])
        position += whitespace.end()
        comment = LEXEME.match(text, position)
        if not comment or not comment[0].startswith(("//", "/*")):
            break
        body = comment[0]
        if "eve-test-policy:" in body or body.strip() in {"// clang-format off", "// clang-format on"}:
            removed += len(body.splitlines())
        position = comment.end()
    return len(text.splitlines()) - removed


def audit(data: dict, inventory: dict, declarations: list) -> tuple[dict, list[str]]:
    data = test_levels.expanded_catalogue(data, inventory)
    modules = {m.name: {"directory": m.dir, "layer": m.layer, "unit_sources": [],
                        "unit_cases": 0, "integration_tasks": {}, "references": [],
                        "api_symbol_evidence": [], "implementation_kind": "implementation"}
               for m in declarations}
    by_directory = sorted(declarations, key=lambda m: len(m.dir), reverse=True)
    errors = []
    tasks: dict[str, dict] = {}
    symbols = {}
    for declaration in declarations:
        base = ROOT / "src" / ("engine" if getattr(declaration, "core", False) else "modules") / declaration.dir
        cpp = list(base.glob("*.cpp"))
        implementation = "\n".join(p.read_text(encoding="utf-8") for p in cpp)
        headers = "\n".join(p.read_text(encoding="utf-8") for p in [*base.glob("*.h"), *base.glob("*.hpp")])
        declared = set(re.findall(r'\b(?:class|struct)\s+(?:EVENGINE_API_\w+\s+)?([A-Z]\w*)\s*(?:final\s*)?(?::[^;{]*)?\{', headers))
        declared.update(re.findall(r'^(?!return\b|auto\b)[A-Za-z_][^\n;{}=]*?\b([A-Z]\w*)::\w+\s*\(', implementation, re.MULTILINE))
        if declaration.name == "procgen_graphics_editing":
            declared.update({"createHeightmapMesh", "updateHeightmapMesh"})
        symbols[declaration.name] = declared - {"Result", "Value", "Status", "Impl", "Data", "Target", "Event"}
        if cpp and re.fullmatch(r'\s*(?:#include[^\n]*\n|namespace[^{}]*\{|\}|//[^\n]*\n|constexpr\s+int\s+\w+\s*=\s*0\s*;|\s)*', implementation):
            modules[declaration.name]["implementation_kind"] = "type-facade-and-link-anchor"
    for source, policy in data["sources"].items():
        module = policy.get("module")
        if module not in modules:
            errors.append(f"{source}: missing or undeclared owner module {module}")
            continue
        levels = {test_levels.CLASSIFICATIONS[r][0] for r in policy["cases"]}
        if source.startswith("unit/"):
            if not source.startswith(f"unit/{module}/") or levels != {"unit"}:
                errors.append(f"{source}: unit path/owner/level mismatch")
            modules[module]["unit_sources"].append(source)
            modules[module]["unit_cases"] += sum(len(names) for names in policy["cases"].values())
        elif source.startswith("integration/"):
            task = policy.get("task")
            if not task or not source.startswith(f"integration/{task}/") or levels != {"integration"}:
                errors.append(f"{source}: integration task/path/level mismatch")
            else:
                tasks.setdefault(task, {"sources": [], "modules": set(), "cases": 0})
                tasks[task]["sources"].append(source)
                tasks[task]["cases"] += sum(len(names) for names in policy["cases"].values())
                for owner in policy.get("modules", [module]):
                    if owner not in modules:
                        errors.append(f"{source}: undeclared composition owner {owner}")
                        continue
                    tasks[task]["modules"].add(owner)
                    modules[owner]["integration_tasks"].setdefault(task, []).append(source)
        elif "/" not in source and policy["role"] == "tests":
            errors.append(f"{source}: case-owning desktop source outside unit/integration layout")
        text = inventory[source]["text"]
        tokens = set(re.findall(r'\b[A-Za-z_]\w*\b', text))
        for name, names in symbols.items():
            hits = sorted(names & tokens)
            if hits:
                modules[name]["api_symbol_evidence"].append({"source": source, "symbols": hits,
                                                             "levels": sorted(levels)})
                if policy.get("task") in tasks:
                    tasks[policy["task"]]["modules"].add(name)
        for _delimiter, include in literal_includes(text):
            for declaration in by_directory:
                if include.startswith(declaration.dir + "/"):
                    reference = {"source": source, "include": include,
                                 "levels": sorted(levels), "role": policy["role"]}
                    if reference not in modules[declaration.name]["references"]:
                        modules[declaration.name]["references"].append(reference)
                    if policy.get("task") in tasks:
                        tasks[policy["task"]]["modules"].add(declaration.name)
                    break
    for name, module in modules.items():
        unit_sources = module["unit_sources"]
        lines = sum(source_line_count(inventory[source]["text"]) for source in unit_sources)
        if len(unit_sources) > 1 and lines <= 5000:
            errors.append(f"{name}: {len(unit_sources)} unit files contain only {lines} lines; consolidate below 5000 lines")
        for source in unit_sources:
            if source_line_count(inventory[source]["text"]) > 5000:
                errors.append(f"{source}: unit file exceeds 5000 lines; split along responsibilities")
    for module in modules.values():
        module["status"] = ("local-rules-recorded" if module["unit_cases"] else
                            "task-tests-recorded" if module["integration_tasks"] else
                            "referenced-by-other-tests" if module["references"] else
                            "api-symbol-in-other-tests" if module["api_symbol_evidence"] else
                            "type-facade-no-independent-rules" if module["implementation_kind"] == "type-facade-and-link-anchor" else
                            "no-direct-test-evidence")
        module["unit_sources"].sort()
    for task in tasks.values():
        task["modules"] = sorted(task["modules"])
        task["sources"].sort()
    counts = Counter(m["status"] for m in modules.values())
    report = {"schema": "evengine.test-module-audit", "version": 1,
              "module_count": len(modules), "status_counts": dict(sorted(counts.items())),
              "modules": dict(sorted(modules.items())), "tasks": dict(sorted(tasks.items()))}
    return report, errors


def markdown(report: dict) -> str:
    lines = ["# Module test evidence", "", "Generated by `scripts/test_module_coverage.py`; do not edit.", "",
             "The module manifest owns declarations; canonical test paths own unit modules and",
             "integration tasks. Test source annotations own classification exceptions and integration module",
             "ownership. References are header/API-name evidence, not measured behavior/branch",
             "coverage. Missing local-rule coverage is reported explicitly; no empty assertion",
             "or placeholder test is counted as coverage.", "",
             f"Declared modules: **{report['module_count']}**. Task groups: **{len(report['tasks'])}**.", ""]
    for status, count in report["status_counts"].items():
        lines.append(f"- {status}: {count}")
    lines += ["", "## Gaps requiring behavioral review", ""]
    for name, module in report["modules"].items():
        if not module["unit_cases"]:
            lines.append(f"- `{name}` (`{module['directory']}`): {module['status']}; "
                         f"{len(module['references'])} direct header references; {len(module['api_symbol_evidence'])} API-name references. "
                         "A composition/adapter reference does not prove local rules are tested.")
    lines += ["", "## All modules", ""]
    for name, module in report["modules"].items():
        lines += [f"### {name}", "", f"Source directory: `src/{'engine' if name in {'common', 'os', 'cmdline'} else 'modules'}/{module['directory']}`. "
                  f"Status: **{module['status']}**. Local cases: **{module['unit_cases']}**.", ""]
        if module["implementation_kind"] == "type-facade-and-link-anchor":
            lines.append("This source package forwards canonical types and owns a link anchor; it has no independent runtime rules.")
        for source in module["unit_sources"]:
            lines.append(f"- Unit: [{source}]({source})")
        for task, sources in sorted(module["integration_tasks"].items()):
            lines.append(f"- Integration task `{task}`: " + ", ".join(f"[{Path(s).name}]({s})" for s in sources))
        if module["references"]:
            referenced = sorted({r['source'] for r in module['references']})
            lines.append("- Direct header evidence: " + ", ".join(f"[{Path(s).name}]({s})" for s in referenced))
        if module["api_symbol_evidence"] and not module["references"]:
            referenced = sorted({r['source'] for r in module['api_symbol_evidence']})
            lines.append("- API-name evidence (includes script strings/shared declarations; review assertions): " +
                         ", ".join(f"[{Path(s).name}]({s})" for s in referenced))
        lines.append("")
    lines += ["## Integration tasks", ""]
    for name, task in report["tasks"].items():
        lines += [f"### {name}", "", f"Cases: {task['cases']}. Referenced/owning modules: " + ", ".join(f"`{m}`" for m in task["modules"]) + ".", ""]
        lines.extend(f"- [{Path(source).name}]({source})" for source in task["sources"])
        lines.append("")
    return "\n".join(lines)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, help="Write a generated Markdown report, e.g. build/reports/module-test-coverage.md")
    args = parser.parse_args()
    data = test_levels.source_catalogue()
    inventory = test_levels.source_inventory(ROOT / "test")
    report, errors = audit(data, inventory, check_module_manifest.parse_manifest())
    if errors:
        print("\n".join(errors), file=sys.stderr)
        return 1
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(markdown(report), encoding="utf-8")
    print(f"Module evidence: {report['module_count']} modules, {len(report['tasks'])} tasks; {report['status_counts']}")
    return 0


if __name__ == "__main__":
    utf8_stdio.enable_utf8_stdio()
    sys.exit(main())
