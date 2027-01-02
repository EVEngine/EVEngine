"""story-scene-agent unit tests (dry-run: no engine, no network, no models)."""

from __future__ import annotations

import json
import sys
from unittest.mock import Mock
import pytest
from pathlib import Path

PKG_DIR = Path(__file__).resolve().parents[1]
if str(PKG_DIR) not in sys.path:
    sys.path.insert(0, str(PKG_DIR))

REPO = Path(__file__).resolve().parents[3]
CREATIVE = REPO / "tools" / "creative-brain"
if str(CREATIVE) not in sys.path:
    sys.path.insert(0, str(CREATIVE))

from story_scene_agent.executor import MemorySceneExecutor  # noqa: E402
from story_scene_agent.orchestrator import StorySceneBrain  # noqa: E402
from story_scene_agent.story import parse_stage  # noqa: E402


def test_parse_stage_night_forest():
    brief = parse_stage("月光下的幽暗森林，树影摇曳，冒险者在木桥边遇到巨龙的宝藏")
    assert brief.timeOfDay == "night"
    assert brief.beats >= 1
    assert "tree" in {f["kind"] for f in brief.focal}
    assert brief.centerpiece is not None


def test_parse_stage_empty():
    brief = parse_stage("")
    assert brief.beats == 1
    assert brief.focal == []
    assert brief.centerpiece is None


def test_plan_build_no_llm():
    brain = StorySceneBrain({}, dry_run=True)
    stage = parse_stage("snowy tundra with scattered rocks at dusk")
    plan = brain.build_plan("snowy tundra with scattered rocks at dusk", stage)
    actions = [s.action for s in plan.steps]
    assert "terrain" in actions
    assert "set_lighting" in actions
    assert "place" in actions
    assert plan.config.lighting.timeOfDay == stage.timeOfDay


def test_memory_executor_roundtrip():
    ex = MemorySceneExecutor()
    ex.reset()
    assert ex.spawn({"id": "hero", "kind": "pillar", "pos": [1.0, 0.0, 2.0]})["ok"]
    assert ex.spawn({"id": "dragon", "kind": "rock"})["ok"]
    info = ex.info()
    assert info["count"] == 2
    assert ex.modify("move_object", "hero", {"pos": [5.0, 1.0, 5.0]})["ok"]
    assert ex.props["hero"]["pos"] == [5.0, 1.0, 5.0]
    assert ex.modify("remove_object", "dragon", {})["ok"]
    assert ex.info()["count"] == 1
    assert len(ex.cameras(3)) == 3
    assert ex.cameras(3)[0]["id"] == "cam_0"


def test_full_dryrun_loop(tmp_path):
    out_dir = str(tmp_path)
    cfg = {
        "creative": {"catalog": str(CREATIVE / "catalogs" / "assets.example.json"), "seed": 7},
        "stage": {"default_camera": {"eye": [0, 12, 22], "target": [0, 1, 0], "fov": 55}},
        "qc": {"max_rounds": 3, "targets": ["scene"]},
        "output": {"out_dir": out_dir},
    }
    brain = StorySceneBrain(cfg, dry_run=True, trace=False)
    result = brain.run("moonlit duel between a knight and a dragon before an old castle",
                       scene_id="duel", out_dir=out_dir)
    assert result["stage"]["beats"] >= 1
    assert result["plan"]["steps"]
    assert result["build"], "build log must not be empty"
    assert result["final"]["info"]["count"] > 0
    assert "passed" in result["qc"]
    assert isinstance(result["qc"]["rounds_used"], int)
    report = Path(out_dir) / brain.cfg["output"]["report"]
    assert report.exists()
    data = json.loads(report.read_text(encoding="utf-8"))
    assert data["story"]
    assert data["stage"]["atmosphere"]


def test_creative_brain_snippet_targets_kit():
    from brain.mcp import snippet_for_step  # type: ignore

    src = snippet_for_step("place", "tree", {"x": 4, "y": 5, "seed": 9})
    assert "scene_director.modify" in src
    assert "add_object" in src
    src2 = snippet_for_step("set_lighting", "scene", {"timeOfDay": "night"})
    assert "lighting" in src2


def test_live_executor_does_not_hide_kit_or_command_failure(monkeypatch):
    from story_scene_agent.executor import McpSceneExecutor
    executor = McpSceneExecutor()
    executor.client = Mock()
    executor.client.run_script.side_effect = RuntimeError("kit rejected")
    with pytest.raises(RuntimeError, match="kit rejected"):
        executor.spawn({"id": "hero"})
    executor.client.call_tool.assert_not_called()
    executor._kit_installed = True
    executor.client.call_tool.return_value = '{"ok":false,"error":"invalid scene"}'
    with pytest.raises(RuntimeError, match="invalid scene"):
        executor.reset()
    with pytest.raises(RuntimeError, match="invalid scene"):
        executor.spawn({"id": "hero"})


def test_brain_config_does_not_alias_caller():
    cfg = {"stage": {"default_camera": {"eye": [1, 2, 3]}}}
    brain = StorySceneBrain(cfg, dry_run=True)
    brain.cfg["stage"]["default_camera"]["eye"][0] = 99
    assert cfg["stage"]["default_camera"]["eye"] == [1, 2, 3]


def test_config_paths_are_relative_to_config_file(tmp_path):
    from story_scene_agent.config import load_config
    path = tmp_path / "config.json"
    path.write_text(json.dumps({"creative": {"catalog": "assets.json"}, "qc": {"config": "qc.json"}}), encoding="utf-8")
    cfg = load_config(str(path))
    assert cfg["creative"]["catalog"] == str(tmp_path / "assets.json")
    assert cfg["qc"]["config"] == str(tmp_path / "qc.json")


def test_failed_build_does_not_start_qc(tmp_path, monkeypatch):
    brain = StorySceneBrain({}, dry_run=True)
    monkeypatch.setattr(brain, "build_plan", lambda *args: object())
    monkeypatch.setattr(brain, "build_scene", lambda *args: [{"step": "terrain", "ok": False}])
    qc = Mock()
    monkeypatch.setattr(brain, "run_qc", qc)
    with pytest.raises(RuntimeError, match="construction failed"):
        brain.run("story", out_dir=str(tmp_path))
    qc.assert_not_called()


def test_final_views_apply_their_actual_camera(tmp_path):
    executor = Mock()
    cameras = [{"id": "a", "eye": [1, 2, 3]}, {"id": "b", "eye": [4, 5, 6]}]
    executor.cameras.return_value = cameras
    executor.screenshot.side_effect = lambda path: {"path": path}
    brain = StorySceneBrain({})
    brain.finalize(executor, parse_stage("story"), None, str(tmp_path))
    assert [call.args[0] for call in executor.set_camera.call_args_list] == cameras
