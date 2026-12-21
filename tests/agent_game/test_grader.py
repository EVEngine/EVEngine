"""Evidence integrity and missing-evidence gates for the independent grader."""
import copy
import hashlib
import importlib.util
import json
from pathlib import Path
import tempfile
import shutil
import subprocess
from unittest import mock
import unittest

SPEC = importlib.util.spec_from_file_location(
    "quality_grade", Path(__file__).resolve().parents[2] / "benchmarks/agent-game/grader/grade.py"
)
grade = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(grade)


class GraderTests(unittest.TestCase):
    def test_schema_dimension_keys_match_rubric(self):
        rubric = grade.read(grade.ROOT / "rubric.json")
        schema = grade.read(grade.ROOT / "grade.schema.json")
        dims = schema["properties"]["dimensions"]
        self.assertEqual(set(dims["properties"]), set(rubric["dimensions"]))
        self.assertEqual(set(dims["required"]), set(rubric["dimensions"]))

    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        root = Path(self.temp.name)
        self.path = root / "packet.json"
        evidence = []
        for ident, kind in [("S1", "image"), ("F0", "test_report")]:
            p = root / (ident + ".fixture")
            p.write_text("unit test fixture", encoding="utf-8")
            evidence.append(dict(id=ident, kind=kind, path=p.name,
                                 sha256=hashlib.sha256(p.read_bytes()).hexdigest(), description=ident))
        self.packet = dict(schema="evengine.agent-game.quality-packet", version=1,
                           case_id="anonymous-1", task="Collect ten coins", evidence=evidence)
        self.path.write_text(json.dumps(self.packet), encoding="utf-8")
        self.packet, self.files = grade.packet_files(self.path)
        rubric = grade.read(grade.ROOT / "rubric.json")
        dims = {}
        for key, rule in rubric["dimensions"].items():
            available = set(rule["requires"]).issubset({"image", "test_report"})
            dims[key] = dict(score=3 if available else None,
                             confidence="medium" if available else "insufficient",
                             evidence_ids=["S1", "F0"] if available else [],
                             reason="Evidence supported" if available else "Required evidence missing")
        self.result = dict(schema="evengine.agent-game.quality-grade", version=1,
                           rubric_version=1, case_id="anonymous-1", dimensions=dims,
                           limitations=["No motion evidence"], summary="Provisional")

    def test_valid_static_grade_leaves_motion_and_code_unknown(self):
        checked = grade.validate_grade(self.result, self.packet, self.files)
        self.assertIsNone(checked["dimensions"]["motion_stability"]["score"])
        self.assertIsNone(checked["dimensions"]["code_maintainability"]["score"])

    def test_cannot_invent_motion_score(self):
        result = copy.deepcopy(self.result)
        result["dimensions"]["motion_stability"].update(score=5, confidence="high", evidence_ids=["S1"])
        with self.assertRaises(ValueError):
            grade.validate_grade(result, self.packet, self.files)

    def test_unknown_evidence_reference_rejected(self):
        result = copy.deepcopy(self.result)
        result["dimensions"]["ui_readability"]["evidence_ids"] = ["made-up"]
        with self.assertRaises(ValueError):
            grade.validate_grade(result, self.packet, self.files)

    def test_feedback_needs_cited_transition_facts(self):
        result = copy.deepcopy(self.result)
        result["dimensions"]["feedback_clarity"]["evidence_ids"] = ["S1"]
        with self.assertRaises(ValueError):
            grade.validate_grade(result, self.packet, self.files)

    def test_packet_tampering_rejected(self):
        (self.path.parent / "S1.fixture").write_text("changed", encoding="utf-8")
        with self.assertRaises(ValueError):
            grade.packet_files(self.path)

    def test_path_escape_rejected(self):
        packet = copy.deepcopy(self.packet)
        packet["evidence"][0]["path"] = "../outside.png"
        self.path.write_text(json.dumps(packet), encoding="utf-8")
        with self.assertRaises(ValueError):
            grade.packet_files(self.path)

    def test_unknown_fields_and_case_identity_rejected(self):
        result = copy.deepcopy(self.result)
        result["overall_winner"] = "anonymous-1"
        with self.assertRaises(grade.jsonschema.ValidationError):
            grade.validate_grade(result, self.packet, self.files)
        result = copy.deepcopy(self.result)
        result["case_id"] = "other-case"
        with self.assertRaises(ValueError):
            grade.validate_grade(result, self.packet, self.files)


    def test_source_requires_version_two_and_supports_maintainability(self):
        source = self.path.parent / "source.txt"
        source.write_text("function reset() { state = initial_state(); }", encoding="utf-8")
        entry = dict(id="C0", kind="source", path=source.name,
                     sha256=hashlib.sha256(source.read_bytes()).hexdigest(), description="Unblinded source")
        packet = copy.deepcopy(self.packet)
        packet["evidence"].append(entry)
        self.path.write_text(json.dumps(packet), encoding="utf-8")
        with self.assertRaises(ValueError):
            grade.packet_files(self.path)
        packet["version"] = 2
        self.path.write_text(json.dumps(packet), encoding="utf-8")
        packet, files = grade.packet_files(self.path)
        result = copy.deepcopy(self.result)
        result["dimensions"]["code_maintainability"].update(
            score=3, confidence="medium", evidence_ids=["C0"])
        grade.validate_grade(result, packet, files)
        result["dimensions"]["code_maintainability"]["evidence_ids"] = ["F0"]
        with self.assertRaises(ValueError):
            grade.validate_grade(result, packet, files)


    def video_packet(self):
        packet = copy.deepcopy(self.packet)
        packet["version"] = 3
        packet["evidence"][0]["kind"] = "video"
        packet["temporal_windows"] = [dict(evidence_id="S1", start=0, end=2, fps=6)]
        return packet

    def test_video_unlocks_only_with_v3_bounded_temporal_evidence(self):
        packet = self.video_packet()
        self.path.write_text(json.dumps(packet), encoding="utf-8")
        packet, files = grade.packet_files(self.path)
        result = copy.deepcopy(self.result)
        result["dimensions"]["motion_stability"].update(score=3, confidence="low", evidence_ids=["S1"])
        # No images remain: image-dependent dimensions must stay unknown.
        for key in ["visual_composition", "visual_consistency", "ui_readability", "interaction_guidance", "feedback_clarity"]:
            result["dimensions"][key].update(score=None, confidence="insufficient", evidence_ids=[])
        grade.validate_grade(result, packet, files)
        for window in [dict(evidence_id="S1", start=0, end=10, fps=12),
                       dict(evidence_id="S1", start=float("nan"), end=2, fps=6),
                       dict(evidence_id="F0", start=0, end=2, fps=6),
                       dict(evidence_id="S1", start=2, end=1, fps=6)]:
            bad = copy.deepcopy(packet)
            bad["temporal_windows"] = [window]
            self.path.write_text(json.dumps(bad), encoding="utf-8")
            with self.assertRaises(ValueError):
                grade.packet_files(self.path)

    def test_missing_decoder_fails_without_fabricated_video_evidence(self):
        packet = self.video_packet()
        with mock.patch.object(grade.subprocess, "run", side_effect=FileNotFoundError("ffprobe")):
            with self.assertRaises(FileNotFoundError):
                grade.decode_video(packet, self.files, self.path.parent)

    @unittest.skipUnless(shutil.which("ffmpeg") and shutil.which("ffprobe"), "video tools unavailable")
    def test_decoder_emits_real_pngs_and_rejects_window_past_end(self):
        root = self.path.parent
        video = root / "synthetic.mp4"
        subprocess.run(["ffmpeg", "-v", "error", "-f", "lavfi", "-i", "color=c=blue:s=64x64:r=30:d=0.5",
                        "-c:v", "libx264", "-pix_fmt", "yuv420p", str(video)], check=True, capture_output=True)
        packet = self.video_packet()
        packet["temporal_windows"][0].update(end=0.4, fps=5)
        files = {"S1": (dict(id="S1", kind="video"), video)}
        output = root / "decoded"
        output.mkdir()
        images, manifest = grade.decode_video(packet, files, output)
        self.assertEqual(len(images), 2)
        self.assertEqual([m["sample_seconds"] for m in manifest], [0, 0.2])
        self.assertTrue(all(p.read_bytes().startswith(b"\x89PNG") for p in images))
        packet["temporal_windows"][0]["end"] = 2
        with self.assertRaises(ValueError):
            grade.decode_video(packet, files, output)
