"""Accounting and fail-closed checks for benchmark manifests."""
import importlib.util
from pathlib import Path
import tempfile
import unittest

SPEC = importlib.util.spec_from_file_location(
    "score", Path(__file__).resolve().parents[2] / "benchmarks/agent-game/score.py"
)
score = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(score)


class ScoreTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.path = Path(self.temp.name) / "run.json"
        (self.path.parent / "evidence.md").write_text("fixture evidence", encoding="utf-8")
        self.run = dict(score.TEMPLATE, status="completed", wall_seconds=100,
                        active_seconds=80, human_seconds=0, first_frame_seconds=10,
                        playable_seconds=30, accepted_seconds=90, checks_passed=8,
                        cold_start_passed=True, blocking_crash=False, visual_score=75,
                        human_interventions=0, input_tokens=100, cached_input_tokens=80,
                        output_tokens=20, evidence=["evidence.md"])

    def test_cached_input_not_double_counted(self):
        score.validate(self.run, self.path)
        self.assertEqual(score.total_tokens(self.run), 120)

    def test_failed_cost_is_charged_and_unknown_not_zero(self):
        failed = dict(self.run, status="timeout", accepted_seconds=None,
                      checks_passed=4, input_tokens=None, cached_input_tokens=None)
        score.validate(failed, self.path)
        group = score.summary([self.run, failed])["groups"][0]
        self.assertEqual(group["success_rate"], 0.5)
        self.assertEqual(group["wall_seconds_per_success_all_attempts"], 200)
        self.assertIsNone(group["tokens_per_success_all_attempts"])
        self.assertEqual(group["unknown_token_runs"], 1)

    def test_zero_success_is_undefined(self):
        failed = dict(self.run, status="failed", accepted_seconds=None, checks_passed=0)
        group = score.summary([failed])["groups"][0]
        self.assertIsNone(group["wall_seconds_per_success_all_attempts"])

    def test_rejects_invalid_or_unsubstantiated_records(self):
        changes = [dict(status="pending"), dict(wall_seconds=float("nan")),
                   dict(active_seconds=101), dict(cached_input_tokens=101),
                   dict(evidence=["missing"]), dict(checks_passed=9),
                   dict(visual_score=20), dict(accepted_seconds=None),
                   dict(first_frame_seconds=50), dict(version=True),
                   dict(input_tokens=True), dict(extra="unknown")]
        for change in changes:
            with self.subTest(change=change), self.assertRaises(ValueError):
                score.validate(dict(self.run, **change), self.path)

    def test_configurations_not_pooled(self):
        other = dict(self.run, configuration="different-model")
        self.assertEqual(len(score.summary([self.run, other])["groups"]), 2)

    def test_over_budget_completion_is_not_accepted(self):
        for changes in (dict(input_tokens=8000000, output_tokens=1),
                        dict(wall_seconds=3601)):
            with self.subTest(changes=changes):
                run = dict(self.run, accepted_seconds=None, **changes)
                score.validate(run, self.path)
                self.assertFalse(score.successful(run))
                self.assertEqual(score.summary([run])["groups"][0]["successes"], 0)

    def test_unknown_usage_cannot_prove_budget_compliance(self):
        run = dict(self.run, input_tokens=None, cached_input_tokens=None,
                   accepted_seconds=None)
        score.validate(run, self.path)
        self.assertFalse(score.successful(run))

    def test_exact_budget_boundary_is_eligible(self):
        run = dict(self.run, input_tokens=7999980, output_tokens=20,
                   wall_seconds=3600)
        score.validate(run, self.path)
        self.assertTrue(score.successful(run))

    def test_legacy_budget_is_preserved_and_not_pooled(self):
        legacy = dict(self.run, version=1, input_tokens=300000,
                      accepted_seconds=None)
        current = dict(self.run, input_tokens=300000)
        score.validate(legacy, self.path)
        score.validate(current, self.path)
        self.assertFalse(score.successful(legacy))
        self.assertTrue(score.successful(current))
        self.assertEqual(len(score.summary([legacy, current])["groups"]), 2)
