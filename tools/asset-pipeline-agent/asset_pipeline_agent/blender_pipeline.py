"""Headless Blender 处理管线编排器：写 job.json -> 子进程跑 standardize.py -> 读 result.json。

子进程失败 / bpy 不可用时不抛出，返回 BlenderResult(ok=False)，由 ReAct 大脑转下一候选。
"""

from __future__ import annotations

import json
import math
import os
import subprocess
import time
from typing import Dict

from .cache import AssetCache
from .report import BlenderResult


class BlenderPipeline:
    def __init__(self, cfg, cache: AssetCache, dry_run: bool = False):
        self.cfg = cfg["blender"]
        self.cache = cache
        self.dry_run = dry_run
        self.python = self.cfg.get("python", "py -3.13")
        self.script = self._resolve_script(self.cfg.get("script", "blender_scripts/standardize.py"))
        self.timeout = int(self.cfg.get("timeout_s", 600))

    @staticmethod
    def _resolve_script(script: str) -> str:
        if os.path.isabs(script):
            return script
        here = os.path.dirname(os.path.abspath(__file__))
        # 相对包路径：blender_scripts 在 tools/asset-pipeline-agent/ 下。
        return os.path.normpath(os.path.join(here, "..", script))

    @staticmethod
    def _python_split(python: str) -> list:
        # 支持 "py -3.13" / "python" / "C:/.../python.exe" 等。
        if os.sep in python or python.lower().endswith(".exe"):
            return [python]
        parts = python.split()
        return parts

    def process(self, archive_path: str, work_dir: str, output_path: str,
                candidate, params: Dict) -> BlenderResult:
        """对单个候选执行完整处理；返回 BlenderResult。"""
        t0 = time.time()
        archive_path = os.path.abspath(archive_path)
        work_dir = os.path.abspath(work_dir)
        output_path = os.path.abspath(output_path)
        os.makedirs(work_dir, exist_ok=True)
        job = {
            "archive": archive_path,
            "work_dir": work_dir,
            "output": output_path,
            "result_path": os.path.join(work_dir, "result.json"),
            "license": candidate.license,
            "attribution": candidate.attribution,
            "author_url": candidate.author_url,
            "params": {**self.cfg.get("defaults", {}), **params},
        }
        job_path = os.path.join(work_dir, "job.json")
        with open(job_path, "w", encoding="utf-8") as fh:
            json.dump(job, fh, ensure_ascii=False, indent=2)

        if self.dry_run:
            # 仿真：直接生成占位输出与结果，闭合流程便于无 bpy 环境演示。
            return self._dry(job, work_dir, output_path, t0)

        result_path = job["result_path"]
        if os.path.exists(result_path):
            os.remove(result_path)
        try:
            cmd = self._python_split(self.python) + [self.script, "--job", job_path]
            proc = subprocess.run(
                cmd, capture_output=True, text=True, encoding="utf-8", timeout=self.timeout,
                cwd=os.path.dirname(self.script),
            )
        except subprocess.TimeoutExpired:
            return BlenderResult(ok=False, error="Blender 处理超时", duration_s=round(time.time() - t0, 2))
        except FileNotFoundError as e:
            return BlenderResult(ok=False, error=f"找不到 Python 解释器：{e}", duration_s=round(time.time() - t0, 2))
        except Exception as e:  # noqa: BLE001
            return BlenderResult(ok=False, error=str(e), duration_s=round(time.time() - t0, 2))

        if proc.returncode != 0:
            return BlenderResult(ok=False, error=f"Blender failed: rc={proc.returncode}; {(proc.stderr or chr(32))[-500:]}",
                                 duration_s=round(time.time() - t0, 2))
        if not os.path.isfile(result_path):
            tail = (proc.stderr or "").strip()[-500:]
            return BlenderResult(ok=False, error=f"未生成 result.json；rc={proc.returncode}；stderr={tail}",
                                 duration_s=round(time.time() - t0, 2))
        try:
            with open(result_path, "r", encoding="utf-8") as fh:
                data = json.load(fh)
            if not isinstance(data, dict) or type(data.get("ok")) is not bool:
                raise ValueError("result must contain a boolean ok field")
            if not data["ok"]:
                return BlenderResult(ok=False, error=str(data.get("error") or "Blender rejected the asset"))
            declared = data.get("output")
            if not isinstance(declared, str) or os.path.normcase(os.path.abspath(declared)) != os.path.normcase(output_path):
                raise ValueError("result output does not match the requested artifact")
            if not os.path.isfile(output_path) or os.path.getsize(output_path) == 0:
                raise ValueError("Blender did not produce a nonempty artifact")
            counts = {key: data.get(key, 0) for key in ("vertices", "triangles", "materials", "textures")}
            if any(type(value) is not int or value < 0 for value in counts.values()):
                raise ValueError("result statistics must be nonnegative integers")
            duration = data.get("duration_s", time.time() - t0)
            if type(duration) not in (int, float) or not math.isfinite(duration) or duration < 0:
                raise ValueError("result duration must be finite and nonnegative")
            warnings = data.get("warnings", [])
            if not isinstance(warnings, list) or any(not isinstance(item, str) for item in warnings):
                raise ValueError("result warnings must be strings")
            return BlenderResult(ok=True, output_path=output_path, duration_s=duration,
                                 warnings=warnings, **counts)
        except (OSError, ValueError, OverflowError) as error:
            return BlenderResult(ok=False, error=f"Invalid Blender result: {error}",
                                 duration_s=round(time.time() - t0, 2))

    def _dry(self, job: Dict, work_dir: str, output_path: str, t0: float) -> BlenderResult:
        os.makedirs(os.path.dirname(output_path) or ".", exist_ok=True)
        with open(output_path, "wb") as fh:
            fh.write(b"dry-run placeholder asset")
        os.makedirs(work_dir, exist_ok=True)
        meta = os.path.splitext(output_path)[0] + ".attribution.json"
        with open(meta, "w", encoding="utf-8") as fh:
            json.dump({"license": job.get("license"), "attribution": job.get("attribution")}, fh)
        return BlenderResult(
            ok=True, output_path=output_path, vertices=256, triangles=512,
            materials=1, textures=1, duration_s=round(time.time() - t0, 2),
            warnings=["dry-run: 未调用真实 Blender"],
        )
