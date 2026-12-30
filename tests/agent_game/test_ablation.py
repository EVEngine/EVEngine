"""Paired accounting tests with independent, hash-bound artifacts."""

import hashlib
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest

SPEC = importlib.util.spec_from_file_location(
    "ablation", Path(__file__).resolve().parents[2] / "benchmarks/agent-game/ablation.py"
)
module = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(module)


class AblationTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.manifest = dict(
            schema="evengine.agent-game.ablation",
            version=1,
            batch="fixture",
            case="SIM-01",
            candidate="C2",
            token_budget=1000,
            wall_budget_seconds=60,
            frozen_context=self.ref("env", {"seed": 1}),
            arms={a: self.ref(a, {"profile": a}) for a in ("C0", "C2")},
            pairs=[{"id": "p", "order": ["C2", "C0"], "attempts": {"C0": [], "C2": []}}],
        )
        self.arms = self.manifest["pairs"][0]["attempts"]

    def ref(self, name, value):
        data = json.dumps(value).encode()
        (self.root / name).write_bytes(data)
        return dict(path=name, sha256=hashlib.sha256(data).hexdigest())

    def attempt(self, arm, id, inp, status="complete", duration=5):
        execution = self.ref(
            id,
            dict(
                engine="evengine",
                run=id,
                status=status,
                exit_code=0 if status == "complete" else 1,
                usage=None
                if inp is None
                else dict(input_tokens=inp, cached_input_tokens=2, output_tokens=5),
            ),
        )
        acceptance = "pass" if status == "complete" else "fail"
        proof = self.ref(id + "-accept", {"audited": acceptance})
        clock = self.ref(
            id + "-clock",
            dict(
                schema="evengine.agent-game.terminal-clock",
                version=1,
                execution_sha256=execution["sha256"],
                start_boot="boot",
                end_boot="boot",
                start_ns=((200 if arm == "C0" else 0) + len(self.arms[arm]) * 70) * 10**9,
                end_ns=((200 if arm == "C0" else 0) + len(self.arms[arm]) * 70 + duration) * 10**9,
            ),
        )
        item = dict(id=id, execution=execution, timing=clock, acceptance=acceptance, evidence=proof)
        self.arms[arm].append(item)
        return item

    def result(self):
        path = self.root / "index.json"
        path.write_text(json.dumps(self.manifest), encoding="utf-8")
        return module.report(path, module.plan_digest(self.manifest))

    def test_failed_retries_are_charged(self):
        self.attempt("C0", "a", 80)
        self.attempt("C2", "b", 20, "failed")
        self.attempt("C2", "c", 30)
        r = self.result()
        self.assertEqual(r["median_paired_token_delta"], -25)
        self.assertEqual(r["arms"]["C2"]["tokens_per_success_all_attempts"], 60)
        self.assertEqual(r["arms"]["C2"]["tokens"]["uncached_input"], 46)
        self.assertEqual(r["arms"]["C2"]["confirmed_success_rate"], 0.5)

    def test_missing_receipts_never_become_zero(self):
        self.attempt("C0", "a", None)
        r = self.result()
        self.assertIsNone(r["arms"]["C2"]["tokens"]["total"])
        self.assertEqual(r["arms"]["C0"]["qualification_unknown"], 1)
        self.assertIsNone(r["median_paired_token_delta"])

    def test_zero_exit_does_not_override_budgets_or_absent_clock(self):
        self.attempt("C0", "tokens", 1000)
        self.attempt("C2", "time", 15, duration=61)
        self.attempt("C2", "unverified", 12)["timing"] = None
        r = self.result()
        self.assertEqual(r["arms"]["C0"]["successes"], 0)
        self.assertEqual(r["arms"]["C2"]["successes"], 0)
        self.assertEqual(r["arms"]["C2"]["qualification_unknown"], 1)

    def test_copied_or_tampered_receipts_are_rejected(self):
        self.attempt("C0", "a", 10)
        b = self.attempt("C2", "b", 11)
        b["timing"] = None
        b["execution"] = self.ref("copy", json.loads((self.root / "a").read_bytes()))
        with self.assertRaisesRegex(ValueError, "copied"):
            self.result()
        (self.root / "a").write_text("{}", encoding="utf-8")
        with self.assertRaisesRegex(ValueError, "digest mismatch"):
            self.result()

    def test_unfinished_attempt_keeps_cost_and_outcome_unknown(self):
        evidence = self.ref("incident", {"incident": "lost power"})
        self.arms["C0"].append(
            dict(id="a", execution=None, timing=None, acceptance="unknown", evidence=evidence)
        )
        self.assertEqual(self.result()["arms"]["C0"]["qualification_unknown"], 1)
        self.assertIsNone(self.result()["arms"]["C0"]["tokens"]["total"])

    def test_changed_plan_or_wrong_order_does_not_establish_a_pair(self):
        self.attempt("C2", "candidate", 40)
        self.attempt("C0", "control", 30)
        original = module.plan_digest(self.manifest)
        self.manifest["pairs"][0]["order"].reverse()
        result = self.result()
        self.assertFalse(result["pairs"][0]["observed_order_matches"])
        self.assertIsNone(result["median_paired_token_delta"])
        with self.assertRaisesRegex(ValueError, "frozen plan"):
            module.report(self.root / "index.json", original)

    def test_wrong_boot_is_unknown_and_wrong_binding_is_error(self):
        a = self.attempt("C0", "a", 20)
        clock = json.loads((self.root / "a-clock").read_bytes())
        clock["end_boot"] = "other"
        a["timing"] = self.ref("clock", clock)
        self.assertEqual(self.result()["arms"]["C0"]["qualification_unknown"], 1)
        clock["execution_sha256"] = "0" * 64
        a["timing"] = self.ref("clock", clock)
        with self.assertRaisesRegex(ValueError, "another execution"):
            self.result()
