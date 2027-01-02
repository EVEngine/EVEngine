#!/usr/bin/env python3
"""Validate manually audited run manifests and emit descriptive JSON summaries."""

import argparse
import json
import math
from pathlib import Path
import statistics
import sys

SCHEMA = "evengine.agent-game.run"
WALL_BUDGET_SECONDS = 3600
TOKEN_BUDGETS = {1: 200000, 2: 8000000}
TEMPLATE = {
    "schema": SCHEMA,
    "version": 2,
    "run_id": "replace-me",
    "pair_id": "A-01",
    "task": "A",
    "engine": "evengine",
    "status": "pending",
    "configuration": "frozen-protocol-and-environment-id",
    "wall_seconds": None,
    "active_seconds": None,
    "first_frame_seconds": None,
    "playable_seconds": None,
    "accepted_seconds": None,
    "checks_passed": None,
    "cold_start_passed": None,
    "blocking_crash": None,
    "visual_score": None,
    "human_interventions": None,
    "human_seconds": None,
    "input_tokens": None,
    "cached_input_tokens": None,
    "output_tokens": None,
    "cost_usd": None,
    "evidence": [],
}


def number(value, name, nullable=False, integer=False):
    if nullable and value is None:
        return
    if (isinstance(value, bool) or not isinstance(value, (int, float))
            or not math.isfinite(value) or value < 0
            or (integer and not isinstance(value, int))):
        raise ValueError(f"{name}: expected finite nonnegative {'integer' if integer else 'number'}")


def validate(run, path):
    if not isinstance(run, dict) or set(run) != set(TEMPLATE):
        raise ValueError("fields must match run template exactly")
    if run["schema"] != SCHEMA or type(run["version"]) is not int or run["version"] not in TOKEN_BUDGETS:
        raise ValueError("unsupported schema/version; explicit migration required")
    for name in ("run_id", "pair_id", "configuration"):
        if not isinstance(run[name], str) or not run[name].strip():
            raise ValueError(f"{name}: required nonempty string")
    if run["task"] not in tuple("ABCDEF") or run["engine"] not in ("evengine", "godot"):
        raise ValueError("invalid task/engine")
    if run["status"] not in ("completed", "timeout", "failed", "infrastructure_failure"):
        raise ValueError("pending or unknown status cannot be scored")
    for name in ("wall_seconds", "active_seconds", "human_seconds"):
        number(run[name], name)
    for name in ("first_frame_seconds", "playable_seconds", "accepted_seconds", "visual_score", "cost_usd"):
        number(run[name], name, nullable=True)
    for name in ("checks_passed", "human_interventions"):
        number(run[name], name, integer=True)
    for name in ("input_tokens", "cached_input_tokens", "output_tokens"):
        number(run[name], name, nullable=True, integer=True)
    if run["checks_passed"] > 8 or (run["visual_score"] is not None and run["visual_score"] > 100):
        raise ValueError("check/visual score out of range")
    for name in ("cold_start_passed", "blocking_crash"):
        if type(run[name]) is not bool:
            raise ValueError(f"{name}: expected boolean")
    if run["active_seconds"] > run["wall_seconds"]:
        raise ValueError("active time exceeds wall time")
    times = [run[n] for n in ("first_frame_seconds", "playable_seconds", "accepted_seconds") if run[n] is not None]
    if times != sorted(times) or any(t > run["wall_seconds"] for t in times):
        raise ValueError("milestones must be ordered and within wall time")
    if run["accepted_seconds"] is not None and (run["first_frame_seconds"] is None or run["playable_seconds"] is None):
        raise ValueError("accepted run needs earlier milestone evidence")
    if run["cached_input_tokens"] is not None and (run["input_tokens"] is None or run["cached_input_tokens"] > run["input_tokens"]):
        raise ValueError("cached tokens must be a subset of input tokens")
    if successful(run) != (run["accepted_seconds"] is not None):
        raise ValueError("acceptance timestamp must agree with acceptance gates")
    evidence = run["evidence"]
    if not isinstance(evidence, list) or not evidence:
        raise ValueError("audited evidence index required")
    for item in evidence:
        if not isinstance(item, str) or not item or not (path.parent / item).is_file():
            raise ValueError("every evidence file must exist relative to manifest")
    return run


def successful(run):
    tokens = total_tokens(run)
    return (run["status"] == "completed" and run["checks_passed"] == 8
            and run["cold_start_passed"] and not run["blocking_crash"]
            and run["visual_score"] is not None and run["visual_score"] >= 60
            and run["wall_seconds"] <= WALL_BUDGET_SECONDS
            and tokens is not None and tokens <= TOKEN_BUDGETS[run["version"]])


def total_tokens(run):
    values = [run["input_tokens"], run["output_tokens"]]
    return None if None in values else sum(values)


def summary(runs):
    groups = {}
    for run in runs:
        groups.setdefault((run["version"], run["task"], run["engine"], run["configuration"]), []).append(run)
    result = []
    for (version, task, engine, configuration), group in sorted(groups.items()):
        passed = [r for r in group if successful(r)]
        tokens = [total_tokens(r) for r in group]
        costs = [r["cost_usd"] for r in group]
        result.append({
            "run_version": version, "token_budget": TOKEN_BUDGETS[version],
            "task": task, "engine": engine, "configuration": configuration,
            "runs": len(group), "successes": len(passed),
            "success_rate": len(passed) / len(group),
            "unassisted_successes": sum(r["human_interventions"] == 0 for r in passed),
            "infrastructure_failures": sum(r["status"] == "infrastructure_failure" for r in group),
            "wall_seconds_per_success_all_attempts": sum(r["wall_seconds"] for r in group) / len(passed) if passed else None,
            "tokens_per_success_all_attempts": sum(tokens) / len(passed) if passed and None not in tokens else None,
            "cost_usd_per_success_all_attempts": sum(costs) / len(passed) if passed and None not in costs else None,
            "unknown_cost_runs": sum(c is None for c in costs),
            "unknown_token_runs": sum(t is None for t in tokens),
            "human_seconds_all_attempts": sum(r["human_seconds"] for r in group),
            "human_interventions_all_attempts": sum(r["human_interventions"] for r in group),
            "successful_tta_median_seconds": statistics.median(r["accepted_seconds"] for r in passed) if passed else None,
            "successful_visual_median": statistics.median(r["visual_score"] for r in passed) if passed else None,
            "run_ids": [r["run_id"] for r in group],
        })
    pairs = {}
    for run in runs:
        key = (run["version"], run["configuration"], run["task"], run["pair_id"])
        pairs.setdefault(key, set()).add(run["engine"])
    incomplete = [dict(run_version=k[0], configuration=k[1], task=k[2], pair_id=k[3], present=sorted(v))
                  for k, v in sorted(pairs.items()) if len(v) != 2]
    return {"schema": "evengine.agent-game.summary", "version": 2,
            "incomplete_pairs": incomplete,
            "scope": "descriptive only; no paired inference or automatic evidence verification",
            "groups": result}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)
    init = sub.add_parser("init")
    init.add_argument("path", type=Path)
    report = sub.add_parser("report")
    report.add_argument("paths", nargs="+", type=Path)
    args = parser.parse_args()
    try:
        if args.command == "init":
            with args.path.open("x", encoding="utf-8") as stream:
                json.dump(TEMPLATE, stream, indent=2, ensure_ascii=False)
                stream.write("\n")
            return 0
        runs = [validate(json.loads(p.read_text(encoding="utf-8")), p) for p in args.paths]
        if len({r["run_id"] for r in runs}) != len(runs):
            raise ValueError("duplicate run_id")
        keys = [(r["version"], r["configuration"], r["task"], r["pair_id"], r["engine"]) for r in runs]
        if len(set(keys)) != len(keys):
            raise ValueError("duplicate paired engine slot")
        print(json.dumps(summary(runs), indent=2, ensure_ascii=False, allow_nan=False))
        return 0
    except (OSError, ValueError, TypeError) as error:
        print(f"error: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts"))
    import utf8_stdio

    utf8_stdio.enable_utf8_stdio()
    raise SystemExit(main())
