"""三源信息融合：3D 几何真值 + 本地小模型 + 云端 VLM -> 融合评分与判定。"""

from __future__ import annotations

from typing import Any, Dict, List, Optional

from .report import FrameVerdict, GeometryInfo, Issue, LocalEval, SceneReport, VlmReview

CRITICAL = "critical"
PASS = "PASS"
FAIL = "FAIL"
ESCALATE = "ESCALATE"


def worst_severity(issues: List[Issue]) -> str:
    rank = {"critical": 4, "high": 3, "medium": 2, "low": 1}
    top = "low"
    for i in issues:
        if rank.get(i.severity, 0) > rank.get(top, 0):
            top = i.severity
    return top


def geometry_score(gi: GeometryInfo) -> float:
    score = gi.score
    penalty = 0.0
    rank = {"critical": 0.35, "high": 0.25, "medium": 0.15, "low": 0.05}
    for i in gi.issues:
        penalty = max(penalty, rank.get(i.severity, 0.05))
    return max(0.0, min(1.0, score, 1.0 - penalty))


def needs_escalation(gi: Optional[GeometryInfo], local: Optional[LocalEval], screen_escalate: float) -> bool:
    score = local.score if local else geometry_score(gi) if gi else 0.0
    if score < screen_escalate:
        return True
    return any(i.severity == CRITICAL for i in (gi.issues if gi else []))


def fuse_frame(
    frame_id: str,
    camera: Dict[str, Any],
    geometry: Optional[GeometryInfo],
    local: Optional[LocalEval],
    vlm: Optional[VlmReview],
    weights: Dict[str, float],
    screen_escalate: float,
    pass_threshold: float,
) -> FrameVerdict:
    avail = {}
    issues = []
    for name, evaluation in (("geometry", geometry), ("local", local), ("vlm", vlm)):
        if evaluation is not None:
            avail[name] = geometry_score(evaluation) if name == "geometry" else evaluation.score
            issues.extend(evaluation.issues)
    if not avail:
        return FrameVerdict(frame_id, camera, geometry, local, vlm, 0.0, FAIL, issues)

    escalated = needs_escalation(geometry, local, screen_escalate)
    if escalated and vlm is None:
        verdict = ESCALATE
        final = min(avail.values())
        return FrameVerdict(frame_id, camera, geometry, local, vlm, final, verdict, issues)

    total = sum(weights[k] for k in avail)
    if total <= 0:
        raise ValueError("available inspection sources must have positive total weight")
    final = sum(avail[k] * weights[k] for k in avail) / total

    if vlm is not None and not vlm.passed:
        verdict = FAIL
    elif worst_severity(issues) == CRITICAL:
        verdict = FAIL
    elif final < pass_threshold:
        verdict = FAIL
    else:
        verdict = PASS

    return FrameVerdict(frame_id, camera, geometry, local, vlm, final, verdict, issues)


def aggregate_frames(scene_id: str, round_: int, frames: List[FrameVerdict], pass_threshold: float) -> SceneReport:
    if not frames:
        return SceneReport(scene_id=scene_id, round=round_, frames=[], passed=False, score=0.0, summary="no frames inspected")
    passed = all(f.verdict == PASS for f in frames)
    score = min(f.score for f in frames)
    total_issues = sum(len(f.issues) for f in frames)
    all_issues = [i for f in frames for i in f.issues]
    summary = (
        f"round {round_}: {len(frames)} views, {'PASS' if passed else 'FAIL'} "
        f"(score {score:.2f}, worst {worst_severity(all_issues)}, "
        f"{total_issues} issues)"
    )
    return SceneReport(scene_id=scene_id, round=round_, frames=frames, passed=passed,
                       score=score, summary=summary)
