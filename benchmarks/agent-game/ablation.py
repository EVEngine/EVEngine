"""Report one frozen candidate/control comparison from audited execution artifacts."""

import argparse
import collections
import hashlib
import json
import math
import random
from pathlib import Path
import statistics


def require(ok, message):
    if not ok:
        raise ValueError(message)


def fields(obj, names, label):
    require(
        isinstance(obj, dict) and set(obj) == set(names.split()),
        f"{label}: unexpected or missing fields",
    )


def count(value, label):
    require(type(value) is int and value >= 0, f"{label}: expected nonnegative integer")
    return value


def label(value, name):
    require(isinstance(value, str) and bool(value.strip()), f"empty {name}")
    return value


def total(values):
    values = list(values)
    return None if None in values else sum(values)


def artifact(root, ref):
    fields(ref, "path sha256", "artifact")
    rel = Path(label(ref["path"], "path"))
    require(not rel.is_absolute(), "artifact path must be relative")
    path = (root / rel).resolve(strict=True)
    require(path.is_relative_to(root), "artifact escapes evidence root")
    data = path.read_bytes()
    require(hashlib.sha256(data).hexdigest() == ref["sha256"], f"artifact digest mismatch: {rel}")
    return path, data


def audit_attempt(root, item, seen, token_budget, wall_budget):
    fields(item, "id execution acceptance evidence timing", "attempt")
    run_id = label(item["id"], "attempt id")
    require(run_id not in seen["ids"], f"duplicate attempt id: {run_id}")
    seen["ids"].add(run_id)
    if item["execution"] is None:
        require(
            item["acceptance"] == "unknown" and item["timing"] is None,
            "missing terminal receipt must remain unknown",
        )
        artifact(root, item["evidence"])
        return dict(
            id=run_id,
            status="missing_receipt",
            stop_reason=None,
            acceptance="unknown",
            over_token_budget=None,
            over_wall_budget=None,
            qualified=None,
            tokens=dict.fromkeys(("input", "cached_input", "uncached_input", "output", "total")),
            reported_wall_seconds=None,
            timed_wall_seconds=None,
        )
    path, data = artifact(root, item["execution"])
    require(path not in seen["paths"], f"duplicate execution receipt: {path}")
    seen["paths"].add(path)
    digest = item["execution"]["sha256"]
    require(digest not in seen["digests"], "execution receipt copied into more than one attempt")
    seen["digests"].add(digest)
    execution = json.loads(data)
    require(isinstance(execution, dict), "invalid execution receipt")
    require(execution.get("phase", "create") == "create", "expected creation receipt")
    require(
        execution.get("engine") == "evengine", "only EVEngine SDK ablations belong in this report"
    )
    require(
        execution.get("status")
        in ("complete", "completed", "failed", "timeout", "interrupted", "infrastructure_failure"),
        "missing terminal execution status",
    )
    acceptance = item["acceptance"]
    require(acceptance in ("pass", "fail", "unknown"), "invalid independent acceptance")
    if acceptance != "unknown" or item["evidence"] is not None:
        artifact(root, item["evidence"])
    usage = execution.get("usage")
    used = dict(input=None, cached_input=None, uncached_input=None, output=None, total=None)
    if usage is not None:
        require(isinstance(usage, dict), "invalid usage")
        inp = count(usage.get("input_tokens"), "input_tokens")
        out = count(usage.get("output_tokens"), "output_tokens")
        cached = usage.get("cached_input_tokens")
        if cached is not None:
            count(cached, "cached_input_tokens")
            require(cached <= inp, "cached tokens exceed input")
        used = dict(
            input=inp,
            cached_input=cached,
            uncached_input=None if cached is None else inp - cached,
            output=out,
            total=inp + out,
        )
        require(execution.get("total_tokens", inp + out) == inp + out, "inconsistent total_tokens")
    wall = execution.get("wall_seconds")
    if wall is not None:
        require(
            type(wall) in (int, float) and math.isfinite(wall) and wall >= 0,
            "invalid reported duration",
        )
    code = execution.get("exit_code")
    require(code is None or type(code) is int, "invalid exit code")
    over = used["total"] > token_budget if used["total"] is not None else None
    elapsed_ns = None
    interval = None
    if item["timing"] is not None:
        _, raw = artifact(root, item["timing"])
        clock = json.loads(raw)
        fields(
            clock, "schema version execution_sha256 start_boot end_boot start_ns end_ns", "timing"
        )
        require(
            clock["schema"] == "evengine.agent-game.terminal-clock"
            and type(clock["version"]) is int
            and clock["version"] == 1,
            "unsupported terminal clock",
        )
        require(clock["execution_sha256"] == digest, "terminal clock belongs to another execution")
        start = count(clock["start_ns"], "start_ns")
        end = count(clock["end_ns"], "end_ns")
        if label(clock["start_boot"], "start boot") == label(clock["end_boot"], "end boot"):
            require(end >= start, "monotonic clock ran backwards")
            elapsed_ns = end - start
            interval = [clock["start_boot"], start, end]
    over_wall = None if elapsed_ns is None else elapsed_ns > wall_budget * 1_000_000_000
    if (
        execution["status"] not in ("complete", "completed")
        or code not in (None, 0)
        or acceptance == "fail"
        or over
        or over_wall
    ):
        qualified = False
    elif code == 0 and acceptance == "pass" and over is False and over_wall is False:
        qualified = True
    else:
        qualified = None
    return dict(
        id=run_id,
        status=execution["status"],
        stop_reason=execution.get("stop_reason"),
        acceptance=acceptance,
        over_token_budget=over,
        qualified=qualified,
        tokens=used,
        monotonic_interval=interval,
        reported_wall_seconds=wall,
        timed_wall_seconds=None if elapsed_ns is None else elapsed_ns / 1e9,
        over_wall_budget=over_wall,
    )


def rollup(attempts):
    costs = {
        k: total(a["tokens"][k] for a in attempts) if attempts else None
        for k in ("input", "cached_input", "uncached_input", "output", "total")
    }
    successes = sum(a["qualified"] is True for a in attempts)
    unknown = sum(a["qualified"] is None for a in attempts)
    return dict(
        attempts=len(attempts),
        successes=successes,
        qualification_unknown=unknown,
        confirmed_success_rate=successes / len(attempts) if attempts else None,
        over_budget=sum(a["over_token_budget"] is True for a in attempts),
        tokens=costs,
        tokens_per_success_all_attempts=(
            costs["total"] / successes
            if successes and not unknown and costs["total"] is not None
            else None
        ),
    )


def plan_digest(m):
    fixed = dict(m, pairs=[{"id": p["id"], "order": p["order"]} for p in m["pairs"]])
    return hashlib.sha256(
        json.dumps(fixed, sort_keys=True, separators=(",", ":")).encode()
    ).hexdigest()


def report(manifest_path, expected_digest):
    root = manifest_path.resolve(strict=True).parent
    m = json.loads(manifest_path.read_text(encoding="utf-8"))
    fields(
        m,
        "schema version case batch frozen_context candidate token_budget wall_budget_seconds arms pairs",
        "manifest",
    )
    require(
        m["schema"] == "evengine.agent-game.ablation"
        and type(m["version"]) is int
        and m["version"] == 1,
        "unsupported manifest schema/version",
    )
    candidate = m["candidate"]
    require(candidate in ("C1", "C2", "C3", "C4", "C5", "C6"), "invalid candidate")
    for k in ("case", "batch"):
        label(m[k], k)
    require(count(m["token_budget"], "token_budget") > 0, "zero token budget")
    require(count(m["wall_budget_seconds"], "wall_budget_seconds") > 0, "zero wall budget")
    # These references preserve the audited environment and each SDK/flag identity.
    artifact(root, m["frozen_context"])
    fields(m["arms"], f"C0 {candidate}", "arms")
    for ref in m["arms"].values():
        artifact(root, ref)
    require(
        m["arms"]["C0"]["sha256"] != m["arms"][candidate]["sha256"], "identical arm declarations"
    )
    require(isinstance(m["pairs"], list) and m["pairs"], "empty planned pair list")
    seen = {"ids": set(), "paths": set(), "digests": set()}
    ids = set()
    by_arm = {"C0": [], candidate: []}
    orders = collections.Counter()
    pairs = []
    deltas = []
    for pair in m["pairs"]:
        fields(pair, "id order attempts", "pair")
        pid = label(pair["id"], "pair id")
        require(pid not in ids, "duplicate pair id")
        ids.add(pid)
        require(pair["order"] in (["C0", candidate], [candidate, "C0"]), "invalid planned order")
        orders[pair["order"][0]] += 1
        fields(pair["attempts"], f"C0 {candidate}", "pair attempts")
        blocks = {}
        bundles = {}
        for arm in pair["order"]:
            entries = pair["attempts"][arm]
            require(isinstance(entries, list), "expected list of attempts")
            blocks[arm] = [
                audit_attempt(root, x, seen, m["token_budget"], m["wall_budget_seconds"])
                for x in entries
            ]
            bundles[arm] = rollup(blocks[arm])
            by_arm[arm].extend(blocks[arm])
        costs = [bundles[a]["tokens"]["total"] for a in ("C0", candidate)]
        delta = costs[1] - costs[0] if None not in costs else None
        intervals = [a.get("monotonic_interval") for arm in pair["order"] for a in blocks[arm]]
        actual_order = None
        if all(blocks.values()) and all(intervals) and len({i[0] for i in intervals}) == 1:
            actual_order = all(a[2] <= b[1] for a, b in zip(intervals, intervals[1:]))
        if delta is not None and actual_order is True:
            deltas.append(delta)
        pairs.append(
            dict(
                id=pid,
                planned_order=pair["order"],
                observed_order_matches=actual_order,
                attempts=blocks,
                candidate_minus_control_tokens_all_attempts=delta,
            )
        )
    require(plan_digest(m) == expected_digest, "frozen plan digest mismatch")
    return dict(
        plan_sha256=expected_digest,
        schema="evengine.agent-game.ablation-report",
        version=1,
        case=m["case"],
        batch=m["batch"],
        candidate=candidate,
        token_budget=m["token_budget"],
        wall_budget_seconds=m["wall_budget_seconds"],
        planned_pairs=len(pairs),
        planned_order_balanced=abs(orders["C0"] - orders[candidate]) <= 1,
        pairs_with_verified_order_and_cost=len(deltas),
        median_paired_token_delta=statistics.median(deltas) if deltas else None,
        arms={k: rollup(v) for k, v in by_arm.items()},
        pairs=pairs,
    )


def freeze(args):
    """Index the frozen inputs and assign a balanced order before observing attempts."""
    root = args.manifest.absolute().parent.resolve(strict=True)
    require(
        args.pairs > 0 and args.token_budget > 0 and args.wall_budget_seconds > 0,
        "budgets and pairs must be positive",
    )

    def reference(path):
        path = path.resolve(strict=True)
        require(path.is_relative_to(root), "store frozen artifacts beneath the manifest directory")
        return {
            "path": str(path.relative_to(root)),
            "sha256": hashlib.sha256(path.read_bytes()).hexdigest(),
        }

    rng = random.Random(args.seed)
    first = ["C0", args.candidate] * (args.pairs // 2)
    if args.pairs % 2:
        first.append(rng.choice(["C0", args.candidate]))
    rng.shuffle(first)
    arms = {"C0": reference(args.control), args.candidate: reference(args.treatment)}
    require(arms["C0"]["sha256"] != arms[args.candidate]["sha256"], "identical arm declarations")
    result = dict(
        schema="evengine.agent-game.ablation",
        version=1,
        case=label(args.case, "case"),
        batch=label(args.batch, "batch"),
        frozen_context=reference(args.context),
        candidate=args.candidate,
        arms=arms,
        token_budget=args.token_budget,
        wall_budget_seconds=args.wall_budget_seconds,
        pairs=[],
    )
    for index, arm in enumerate(first, 1):
        result["pairs"].append(
            dict(
                id=f"{args.case}-{index:03}",
                order=[arm, args.candidate if arm == "C0" else "C0"],
                attempts={"C0": [], args.candidate: []},
            )
        )
    with args.manifest.open("x", encoding="utf-8") as stream:
        stream.write(json.dumps(result, indent=2) + "\n")
    return plan_digest(result)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    command = parser.add_subparsers(dest="action", required=True)
    create = command.add_parser("freeze")
    create.add_argument("manifest", type=Path)
    for key in ("context", "control", "treatment"):
        create.add_argument("--" + key, required=True, type=Path)
    for key in ("case", "batch"):
        create.add_argument("--" + key, required=True)
    for key in ("pairs", "seed", "token-budget", "wall-budget-seconds"):
        create.add_argument("--" + key, required=True, type=int)
    create.add_argument("--candidate", choices=[f"C{i}" for i in range(1, 7)], required=True)
    read = command.add_parser("report")
    read.add_argument("manifest", type=Path)
    read.add_argument("--plan-sha256", required=True)
    args = parser.parse_args()
    try:
        if args.action == "freeze":
            print(freeze(args))
        else:
            print(json.dumps(report(args.manifest, args.plan_sha256), indent=2, allow_nan=False))
    except (OSError, TypeError, ValueError) as error:
        parser.exit(2, f"invalid ablation evidence: {error}\n")
