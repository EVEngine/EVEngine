"""工具注册表 dry-run 仿真测试。"""

import unittest
from unittest.mock import Mock

from scene_qc_agent.tools import ToolRegistry
from scene_qc_agent.config import load_config


class TestTools(unittest.TestCase):
    def test_geometry_and_model_issue_admission_share_the_same_contract(self):
        import json
        from scene_qc_agent.mcp_client import McpError
        from scene_qc_agent.pipeline import QcPipeline
        from scene_qc_agent.report import GeometryInfo
        client = Mock()
        registry = ToolRegistry(client, load_config())
        model = Mock()
        pipeline = QcPipeline(self.reg, model, None, load_config())
        for issues in (None, {}, ["lost defect"], [{"severity": "fatal"}], [{"message": []}]):
            with self.subTest(issues=issues):
                payload = json.dumps({"objects": [], "score": 0.8, "issues": issues})
                client.call_tool.return_value = payload
                model.complete.return_value = payload
                with self.assertRaises(McpError):
                    registry.scene_info("f", [])
                with self.assertRaises(ValueError):
                    pipeline.screen_frame("f", {}, "eA==", GeometryInfo())
        for payload in ("{}", '{"objects":{},"issues":[]}', '{"objects":[],"score":NaN}'):
            client.call_tool.return_value = payload
            with self.subTest(payload=payload), self.assertRaises(McpError):
                registry.scene_info("f", [])
        client.call_tool.return_value = '{"props":[],"score":0.8,"issues":[{"code":"overlap","message":"x","severity":"high"}]}'
        geometry = registry.scene_info("f", [])
        self.assertEqual(geometry.score, 0.8)
        self.assertEqual(geometry.issues[0].source, "geometry")

    def test_disabled_models_do_not_manufacture_model_evaluations(self):
        from scene_qc_agent.pipeline import QcPipeline
        from scene_qc_agent.report import GeometryInfo, LocalEval
        pipeline = QcPipeline(self.reg, None, None, load_config())
        geometry = GeometryInfo(score=0.8)
        self.assertIsNone(pipeline.screen_frame("f", {}, "eA==", geometry))
        self.assertIsNone(pipeline.review_frame("f", {}, "eA==", geometry, LocalEval(score=0.8)))
        verdict = pipeline.inspect_frame("scene", 0, 0, {"id": "cam_0"}, ["hero"])
        self.assertIsNone(verdict.local)
        self.assertIsNone(verdict.vlm)
        self.assertEqual(verdict.issues, verdict.geometry.issues)

    def test_vlm_without_local_model_reviews_every_frame_and_propagates_failure(self):
        from scene_qc_agent.models import ModelError
        from scene_qc_agent.pipeline import QcPipeline
        model = Mock()
        model.complete.return_value = '{"score":0.9,"passed":true,"issues":[]}'
        pipeline = QcPipeline(self.reg, None, model, load_config())
        self.reg.dry.quality = 1.0
        verdict = pipeline.inspect_frame("scene", 0, 0, {"id": "cam_0"}, ["hero"])
        model.complete.assert_called_once()
        self.assertIsNone(verdict.local)
        self.assertIsNotNone(verdict.vlm)
        model.complete.side_effect = ModelError("review offline")
        with self.assertRaisesRegex(ModelError, "review offline"):
            pipeline.inspect_frame("scene", 0, 0, {"id": "cam_0"}, ["hero"])

    def test_invalid_model_scores_are_not_perfect_scores(self):
        from scene_qc_agent.report import quality_score
        for value in (None, "invalid", float("nan"), float("inf"), -1, 2, True):
            with self.subTest(value=value), self.assertRaises(ValueError):
                quality_score(value)
        self.assertEqual(quality_score(0.8), 0.8)

    def test_enabled_model_failure_does_not_become_geometry_success(self):
        from scene_qc_agent.models import ModelError
        from scene_qc_agent.pipeline import QcPipeline
        from scene_qc_agent.report import GeometryInfo
        model = Mock()
        model.complete.side_effect = ModelError("offline")
        pipeline = QcPipeline(self.reg, model, None, load_config())
        with self.assertRaisesRegex(ModelError, "offline"):
            pipeline.screen_frame("f", {}, "eA==", GeometryInfo(score=1.0))

    def test_live_arguments_are_not_dropped_by_default_template(self):
        client = Mock()
        client.call_tool.return_value = "ok"
        registry = ToolRegistry(client, load_config())
        registry._call("screenshot", path="actual.png", camera={"id": "c"})
        self.assertEqual(client.call_tool.call_args.args[1]["path"], "actual.png")

    def test_missing_inspection_evidence_is_not_fabricated(self):
        from scene_qc_agent.mcp_client import McpError
        client = Mock()
        registry = ToolRegistry(client, load_config())
        for response in ("", "[]", "null"):
            client.call_tool.return_value = response
            with self.assertRaises(McpError):
                registry.camera_generate(["hero"], 1)
            with self.assertRaises(McpError):
                registry.screenshot({"id": "camera"})
        client.call_tool.return_value = "error: bad script"
        with self.assertRaises(McpError):
            registry.run_script("broken")

    def setUp(self):
        cfg = load_config(None, {"dry_run": True})
        self.reg = ToolRegistry(None, cfg, dry_run=True)

    def test_camera_generate(self):
        cams = self.reg.camera_generate(["hero"], 4)
        self.assertEqual(len(cams), 4)
        self.assertIn("id", cams[0])

    def test_screenshot_returns_b64(self):
        _, b64, _ = self.reg.screenshot({"id": "cam_0"})
        self.assertTrue(b64)

    def test_scene_info_surfaces_issues(self):
        gi = self.reg.scene_info("cam_0", ["hero"])
        self.assertLessEqual(gi.score, 1.0)
        self.assertTrue(isinstance(gi.objects, list))

    def test_scene_modify_improves(self):
        before = self.reg.dry.quality
        self.reg.scene_modify("move_object", "hero", {"hint": "x"})
        self.assertGreater(self.reg.dry.quality, before)


if __name__ == "__main__":
    unittest.main()
