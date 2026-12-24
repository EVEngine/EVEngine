"""Unit tests for deterministic parts (rules + JSON parsing) that need no torch.

Run:  python -m pytest tools/vision-prefilter/test -q
"""

from __future__ import annotations

from vision_prefilter.model import parse_model_result
from vision_prefilter.protocol import ProblemRegion, ProblemType
from vision_prefilter.rules import evaluate


def test_parse_clean_json():
    raw = '{"risk_score": 3, "has_problem": true, "problem_regions": [{"bbox": [1,2,3,4], "type": "道路遮挡"}], "need_high_precision_review": true}'
    out = parse_model_result(raw)
    assert out["risk_score"] == 3
    assert out["has_problem"] is True
    assert out["need_high_precision_review"] is True
    assert out["problem_regions"][0]["type"] == "道路遮挡"


def test_parse_tolerates_fence_and_prose():
    raw = 'Sure! Here is the result:\n```json\n{"risk_score": 2, "has_problem": true, "problem_regions": [], "need_high_precision_review": false}\n```'
    out = parse_model_result(raw)
    assert out["risk_score"] == 2


def test_parse_rejects_invalid_risk_instead_of_repairing_it():
    import pytest
    with pytest.raises(ValueError):
        parse_model_result('{"risk_score": 99, "has_problem": true, "problem_regions": [], "need_high_precision_review": true}')


def test_parse_rejects_non_json():
    import pytest

    with pytest.raises(ValueError):
        parse_model_result("the scene looks fine overall and balanced")


def test_rule_road_occlusion_high_risk():
    geom = "road=(0,0)->(100,0); road blocked at x=50"
    out = evaluate(geom, "", [])
    assert out.risk_score == 3
    assert out.has_problem is True
    assert out.need_high_precision_review is True


def test_rule_road_presence_alone_not_high_risk():
    geom = "road=(0,0)->(100,0)"
    out = evaluate(geom, "", [])
    assert out.risk_score == 0
    assert out.has_problem is False
    assert out.need_high_precision_review is False


def test_rule_vegetation_cluster_medium_risk():
    geom = "treeCluster N=6@(10,10)"
    out = evaluate(geom, "", [])
    assert out.risk_score == 2
    assert out.has_problem is True
    assert out.need_high_precision_review is False


def test_rule_balanced_no_risk():
    out = evaluate("", "", [])
    assert out.risk_score == 0
    assert out.has_problem is False


def test_rule_model_regions_bump():
    region = ProblemRegion(bbox=[0, 0, 10, 10], type=ProblemType.OCCLUSION)
    out = evaluate("", "", [region])
    assert out.risk_score == 3
    assert out.need_high_precision_review is True


def test_protocol_schema_endpoint_returns_json_schemas():
    import json
    from vision_prefilter.server import protocol
    response = json.loads(protocol().body)
    assert response["request_schema"]["type"] == "object"
    assert response["result_schema"]["type"] == "object"


def test_invalid_scene_result_does_not_abort_batch(monkeypatch):
    from vision_prefilter import server
    from vision_prefilter.protocol import SceneInput, BatchRequest
    monkeypatch.setattr(server._backend, "generate", lambda scene: {} if scene.id == "bad" else {
        "risk_score": 0, "has_problem": False, "problem_regions": [], "need_high_precision_review": False})
    response = server.prefilter_batch(BatchRequest(scenes=[SceneInput(id="bad", image="x"), SceneInput(id="good", image="x")]))
    assert not response.results[0].ok
    assert response.results[1].ok


def test_malformed_model_values_do_not_become_safe_defaults():
    import json
    import pytest
    good = {"risk_score": 0, "has_problem": False, "problem_regions": [], "need_high_precision_review": False}
    for value in ({}, {**good, "risk_score": "0"}, {**good, "has_problem": "false"},
                  {**good, "problem_regions": [{"bbox": [1, 2], "type": "unknown"}]},
                  {**good, "unexpected": True}):
        with pytest.raises(ValueError):
            parse_model_result(json.dumps(value))


def test_sparse_region_has_low_risk():
    out = evaluate("", "", [ProblemRegion(bbox=[0, 0, 1, 1], type=ProblemType.SPARSE)])
    assert out.risk_score == 1
    assert out.has_problem


def test_normal_vegetation_and_unrelated_occlusion_are_not_reclassified():
    for geometry in ("vegetation at corner", "tree x=1 y=3", "treeCluster N=1@(2,3)", "road clear; barrel occluded"):
        assert evaluate(geometry, "", []).risk_score == 0
