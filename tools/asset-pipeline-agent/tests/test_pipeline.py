"""外部素材管线单元测试：解析 / 检索过滤 / 缓存MD5 / 干跑处理 / 大脑回退闭环。"""

from __future__ import annotations

import os
import sys
import tempfile
import unittest
import io
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

from asset_pipeline_agent.cache import AssetCache, md5_of
from asset_pipeline_agent.config import load_config
from asset_pipeline_agent.models import parse_json_block
from asset_pipeline_agent.parser import RequirementParser
from asset_pipeline_agent.report import AssetRequest
from asset_pipeline_agent.sources import DryRunSource


class TransportAndCacheTest(unittest.TestCase):
    def test_archive_inputs_do_not_reuse_prior_extractions(self):
        import importlib.util
        import zipfile
        script = Path(__file__).resolve().parents[1] / "blender_scripts" / "standardize.py"
        spec = importlib.util.spec_from_file_location("asset_standardize", script)
        module = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(module)
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            stale = root / "stale.glb"
            stale.write_bytes(b"prior model")
            archive = root / "fresh.zip"
            with zipfile.ZipFile(archive, "w") as zipped:
                zipped.writestr("fresh.obj", "new model")
                zipped.writestr("texture.png", "new texture")
            job = {"archive": str(archive), "work_dir": directory}
            with module.input_source(job) as source:
                extracted = Path(source)
                self.assertEqual(extracted.name, "fresh.obj")
                self.assertEqual(extracted.read_text(encoding="utf-8"), "new model")
                self.assertTrue(extracted.with_name("texture.png").is_file())
            self.assertFalse(extracted.parent.exists())
            self.assertEqual(stale.read_bytes(), b"prior model")
            job["archive"] = str(root / "missing.zip")
            with self.assertRaises(FileNotFoundError), module.input_source(job):
                self.fail("missing explicit archive must not use old work files")

    def test_report_write_failure_is_a_cli_failure(self):
        from asset_pipeline_agent.cli import main
        from asset_pipeline_agent.report import PipelineReport
        from unittest.mock import Mock
        brain, registry = Mock(), Mock()
        brain.run.return_value = PipelineReport(request=AssetRequest(), accepted=1)
        with tempfile.TemporaryDirectory() as directory:
            with patch("asset_pipeline_agent.cli.build_runtime", return_value=(brain, registry)):
                with patch("sys.stdout", new=io.StringIO()), patch("sys.stderr", new=io.StringIO()):
                    self.assertEqual(main(["--request", "stone", "--report", directory]), 1)
            registry.close.assert_called_once()

    def test_blender_relative_script_is_owned_by_the_tool(self):
        from asset_pipeline_agent.blender_pipeline import BlenderPipeline
        root = Path(__file__).resolve().parents[1]
        with patch("os.path.exists", return_value=True):
            self.assertEqual(Path(BlenderPipeline._resolve_script("blender_scripts/standardize.py")),
                             root / "blender_scripts" / "standardize.py")

    def test_explicit_missing_config_is_not_silently_ignored(self):
        with tempfile.TemporaryDirectory() as directory:
            with self.assertRaises(FileNotFoundError):
                load_config(str(Path(directory) / "missing.json"))
            invalid = Path(directory) / "invalid.json"
            invalid.write_text("[]", encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "JSON object"):
                load_config(str(invalid))

    def test_unavailable_engine_cannot_become_a_simulated_success(self):
        from asset_pipeline_agent.registry import AssetRegistry, McpError
        with patch("asset_pipeline_agent.registry.McpClient") as client:
            client.return_value.initialize.side_effect = McpError("unavailable")
            with self.assertRaisesRegex(McpError, "unavailable"):
                AssetRegistry(load_config())
            client.return_value.close.assert_called_once()
        with patch("asset_pipeline_agent.registry.McpClient") as client:
            registry = AssetRegistry(load_config(), dry_run=True)
            self.assertTrue(registry.dry_run)
            client.assert_not_called()

    def test_configuration_instances_are_independent(self):
        first, second = load_config(), load_config()
        first.raw["blender"]["defaults"]["scale"] = 3
        first.raw["license"]["allowed"].clear()
        self.assertEqual(second.raw["blender"]["defaults"]["scale"], 1)
        self.assertTrue(load_config().raw["license"]["allowed"])

    def test_blender_failure_cannot_reuse_stale_success(self):
        from asset_pipeline_agent.blender_pipeline import BlenderPipeline
        from asset_pipeline_agent.report import Candidate
        import subprocess
        with tempfile.TemporaryDirectory() as directory:
            result = Path(directory) / "result.json"
            result.write_text('{"ok":true}', encoding="utf-8")
            pipeline = BlenderPipeline(load_config(), AssetCache(directory))
            with patch("subprocess.run", return_value=subprocess.CompletedProcess([], 1, "", "failed")):
                outcome = pipeline.process("unused", directory, str(Path(directory)/"out.glb"), Candidate(), {})
            self.assertFalse(outcome.ok)
            self.assertFalse(result.exists())

    def test_blender_accepts_only_a_matching_artifact_and_typed_result(self):
        import json
        import subprocess
        from asset_pipeline_agent.blender_pipeline import BlenderPipeline
        from asset_pipeline_agent.report import Candidate
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory) / "out.glb"
            result = Path(directory) / "result.json"
            pipeline = BlenderPipeline(load_config(), AssetCache(directory))
            valid = {"ok": True, "output": str(output), "vertices": 3, "triangles": 1}
            cases = [[], {**valid, "ok": "false"}, valid,
                     {**valid, "output": str(output.with_name("other.glb"))},
                     {**valid, "vertices": -1}, {**valid, "warnings": "warning"},
                     {**valid, "duration_s": float("inf")}, valid]
            for index, payload in enumerate(cases):
                def run(*args, **kwargs):
                    result.write_text(json.dumps(payload), encoding="utf-8")
                    if index > 2:
                        output.write_bytes(b"fixture artifact")
                    return subprocess.CompletedProcess([], 0, "", "")
                with self.subTest(index=index), patch("subprocess.run", side_effect=run):
                    value = pipeline.process("unused", directory, str(output), Candidate(), {})
                    self.assertEqual(value.ok, index == len(cases) - 1, value.error)
                    if value.ok:
                        self.assertEqual(value.triangles, 1)
                        self.assertEqual(value.output_path, str(output))

    def test_bridge_preserves_responses_and_notifications(self):
        from asset_pipeline_agent.registry import BridgeTransport
        with tempfile.TemporaryDirectory() as directory:
            script = Path(directory) / "bridge.py"
            script.write_text("import sys,json\nfor line in sys.stdin:\n p=json.loads(line)\n if 'id' in p: print(json.dumps({'id':p['id'],'result':{'value':'资源'}}),flush=True)\n", encoding="utf-8")
            transport = BridgeTransport(sys.executable, str(script), "localhost", 1, 2000)
            try:
                self.assertEqual(transport.send_recv({"method":"notifications/initialized"}), {})
                request = {"id": 42, "method": "test"}
                self.assertEqual(transport.send_recv(request), {"id":42,"result":{"value":"资源"}})
                self.assertEqual(request["id"], 42)
            finally:
                transport.close()

    def test_tcp_preserves_split_utf8(self):
        from asset_pipeline_agent.registry import TcpTransport
        from unittest.mock import Mock
        transport = TcpTransport("localhost", 1, 1000)
        data = '资源\n'.encode("utf-8")
        transport._sock = Mock()
        transport._sock.recv.side_effect = [data[:1], data[1:4], data[4:]]
        self.assertEqual(transport._read_line(), "资源")

    def test_failed_download_keeps_previous_file(self):
        from asset_pipeline_agent.cache import CacheError
        class Broken(io.BytesIO):
            def read(self, size):
                if self.tell():
                    raise OSError("interrupted")
                return super().read(2)
        with tempfile.TemporaryDirectory() as directory:
            cache = AssetCache(directory)
            target = Path(cache.local_path("asset", ".zip"))
            target.write_bytes(b"old")
            with patch("urllib.request.urlopen", return_value=Broken(b"new")):
                with self.assertRaises(CacheError):
                    cache.download("https://example.test/a", "asset", ".zip", "different")
            self.assertEqual(target.read_bytes(), b"old")
            self.assertEqual(list(target.parent.iterdir()), [target])

    def test_sketchfab_resolves_archive_without_replacing_candidate_url(self):
        from asset_pipeline_agent.sources import resolve_download, SourceError
        from asset_pipeline_agent.report import Candidate
        candidate = Candidate(source="sketchfab", download_url="https://example.test/model/download")
        with patch.dict(os.environ, SKETCHFAB_TOKEN="fixture-token"):
            with patch("asset_pipeline_agent.sources._http_json", return_value={"gltf":{"url":"https://example.test/model.zip"}}) as request:
                self.assertEqual(resolve_download(candidate, load_config()), "https://example.test/model.zip")
                self.assertEqual(request.call_args.args[2], "fixture-token")
            with patch("asset_pipeline_agent.sources._http_json", return_value={}):
                with self.assertRaises(SourceError):
                    resolve_download(candidate, load_config())
        self.assertEqual(candidate.download_url, "https://example.test/model/download")

    def test_source_metadata_and_license_query(self):
        from asset_pipeline_agent.sources import PolyHavenSource, SketchfabSource
        from urllib.parse import parse_qs, urlparse
        with patch("asset_pipeline_agent.sources._http_json", return_value={"a":{"author":{"name":"Author"}}}):
            self.assertEqual(PolyHavenSource({}).search(AssetRequest())[0].author, "Author")
        source = SketchfabSource({})
        source.token = "test"
        with patch("asset_pipeline_agent.sources._http_json", return_value={"results":[{"uid":"a","isDownloadable":True}]}) as request:
            self.assertEqual(source.search(AssetRequest(license="cc-by")), [])
            self.assertEqual(parse_qs(urlparse(request.call_args.args[0]).query)["licenses"], ["cc-by"])


class ParserTest(unittest.TestCase):
    def test_specific_license_and_invalid_model_do_not_corrupt_request(self):
        p = RequirementParser(None, load_config())
        self.assertEqual(p.parse("cc-by-sa model").license, "cc-by-sa")
        self.assertEqual(p.parse("CC0 model").max_triangles, 200000)
        self.assertEqual(p.parse("CC BY 4.0 stone, 面数5000-20000").min_triangles, 5000)

        class Model:
            def complete(self, messages):
                return '{"max_triangles":"many","tags":42,"to_dict":"overwritten"}'

        request = AssetRequest(max_triangles=1200)
        parser = RequirementParser(Model(), load_config())
        with self.assertLogs("asset_pipeline_agent.parser", level="WARNING"):
            result = parser.parse("stone prop", request)
        self.assertIs(result, request)
        self.assertEqual(result.max_triangles, 1200)
        self.assertIsInstance(result.to_dict(), dict)
        self.assertEqual(result.validate(), [])

    def test_invalid_request_fails_without_partial_mutation(self):
        request = AssetRequest(description="old", scale=float("nan"))
        with self.assertRaises(ValueError):
            RequirementParser(None, load_config()).parse("new description", request)
        self.assertEqual(request.description, "old")

    def test_parse_sets_fields_and_license(self):
        p = RequirementParser(None, load_config())
        req = p.parse("需要一个写实风格的石头道具，面数 5000-20000，CC0，导出 glb，Z 轴朝上")
        self.assertEqual(req.style, "realistic")
        self.assertEqual(req.purpose, "prop")
        self.assertEqual(req.license, "cc0")
        self.assertEqual(req.output_format, "glb")
        self.assertEqual(req.up_axis, "Z")
        self.assertLessEqual(req.min_triangles, req.max_triangles)

    def test_illegal_license_corrected(self):
        p = RequirementParser(None, load_config())
        req = p.parse("要一个模型，付费商用，可以随便用")
        self.assertIn(req.license, ("cc0", "cc-by", "cc-by-sa"))

    def test_request_validate(self):
        req = AssetRequest(license="proprietary", output_format="dae")
        self.assertTrue(req.validate())


class SourcesTest(unittest.TestCase):
    def test_dry_run_respects_triangle_budget(self):
        req = AssetRequest(purpose="prop", description="stone", style="low_poly", max_triangles=1500)
        src = DryRunSource({})
        cands = src.search(req)
        self.assertTrue(cands)
        for c in cands:
            self.assertEqual(c.license, "cc0")
            self.assertLessEqual(c.triangles, 1500)
            self.assertTrue(c.attribution)

    def test_candidate_attribution_has_license(self):
        src = DryRunSource({})
        cands = src.search(AssetRequest(purpose="env", description="rock", style="realistic"))
        self.assertTrue(all("CC0" in c.attribution or c.license in c.attribution for c in cands))


class CacheTest(unittest.TestCase):
    def test_md5_roundtrip(self):
        with tempfile.TemporaryDirectory() as d:
            cache = AssetCache(os.path.join(d, "cache"))
            path = cache.local_path("abc", ".zip")
            with open(path, "wb") as fh:
                fh.write(b"hello world")
            self.assertEqual(md5_of(path), "5eb63bbbe01eeed093cb22bb8f5acdc3")

    def test_dry_download_and_reuse(self):
        with tempfile.TemporaryDirectory() as d:
            cache = AssetCache(os.path.join(d, "cache"))
            p1, m1 = cache.download("dry://asset/prop_0", "prop_0", ".zip")
            p2, m2 = cache.download("dry://asset/prop_0", "prop_0", ".zip")
            self.assertEqual(p1, p2)
            self.assertEqual(m1, m2)


class ModelsTest(unittest.TestCase):
    def test_parse_json_block_fenced(self):
        self.assertEqual(parse_json_block('```json\n{"a":1}\n```'), {"a": 1})
        self.assertEqual(parse_json_block('text {"a":2} tail'), {"a": 2})
        self.assertEqual(parse_json_block('text {"a":[{"b":3}]} tail'), {"a": [{"b": 3}]})
        self.assertEqual(parse_json_block('text [{"a":[1]}] tail'), [{"a": [1]}])
        self.assertEqual(parse_json_block('```json\nnull\n```'), None)


class BrainDryRunTest(unittest.TestCase):
    def _build(self, tmp):
        from asset_pipeline_agent.blender_pipeline import BlenderPipeline
        from asset_pipeline_agent.parser import RequirementParser
        from asset_pipeline_agent.react import AssetPipelineBrain
        from asset_pipeline_agent.registry import AssetRegistry

        cfg = load_config()
        cfg.raw["sources"] = {"dry_run": {"enabled": True}}
        cfg.raw["cache"]["dir"] = os.path.join(tmp, "cache")
        cfg.raw["output"]["work_dir"] = os.path.join(tmp, "work")
        cache = AssetCache(cfg["cache"]["dir"])
        blender = BlenderPipeline(cfg, cache, dry_run=True)
        registry = AssetRegistry(cfg, dry_run=True)
        parser = RequirementParser(None, cfg)
        brain = AssetPipelineBrain(parser, [DryRunSource({})], cache, blender, registry, None, cfg, trace=True)
        return brain

    def test_success_ingest(self):
        with tempfile.TemporaryDirectory() as tmp:
            brain = self._build(tmp)
            report = brain.run("需要一块写实的岩石道具，CC0，低模，1000 面，导出 glb")
            self.assertEqual(report.accepted, 1)
            self.assertTrue(report.succeeded)
            self.assertEqual(report.outcomes[0].status, "ACCEPTED")
            self.assertTrue(report.outcomes[0].ingested)
            self.assertIn("engine://asset/", report.outcomes[0].asset_uri)

    def test_fallback_on_failure(self):
        with tempfile.TemporaryDirectory() as tmp:
            brain = self._build(tmp)
            from asset_pipeline_agent.blender_pipeline import BlenderPipeline

            class FailingBlender(BlenderPipeline):
                calls = 0

                def process(self, *a, **k):
                    FailingBlender.calls += 1
                    from asset_pipeline_agent.report import BlenderResult
                    return BlenderResult(ok=False, error="模拟处理失败")

            brain.blender = FailingBlender(brain.cfg, brain.blender.cache, dry_run=True)
            report = brain.run("需要一块岩石道具，CC0，1000 面，导出 glb")
            self.assertEqual(report.accepted, 0)
            self.assertGreaterEqual(report.meta.get("attempted", 0), 1)
            self.assertTrue(report.meta.get("exhausted"))


if __name__ == "__main__":
    unittest.main()
