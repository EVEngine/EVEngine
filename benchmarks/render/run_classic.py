"""Collect deterministic ClassicScenes stills and compare with a prior capture."""
import argparse
import hashlib
import json
import math
import os
from pathlib import Path
import re
import subprocess

from PIL import Image, ImageChops, ImageStat

ROOT = Path(__file__).resolve().parents[2]
ASSETS = ROOT / "test/assets/classic"
SCENES = (
    "cornell", "pbrChart", "sponza", "damagedHelmet", "flightHelmet", "boomBox",
    "scifiHelmet", "metalRoughSpheres", "suzanne", "duck", "avocado", "waterBottle",
    "lantern", "antiqueCamera", "cesiumMilkTruck", "barramundiFish", "corset",
)
PHASES = ("ambient", "dir_lit", "dir_shadows", "point_lit", "ibl_reflect")
SCHEMA = "evengine.classic-stills.v1"


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def asset_hashes(scene):
    if scene == "pbrChart":
        return {}
    folder = ASSETS / re.sub(r"([A-Z])", r"_\1", scene).lower()
    return {p.relative_to(ASSETS).as_posix(): digest(p)
            for p in sorted(folder.rglob("*")) if p.is_file()}


def load_png(path):
    with Image.open(path, formats=["PNG"]) as image:
        return image.convert("RGB")


def collect(folder, scene, log, baseline=None):
    tag = "helmet" if scene == "damagedHelmet" else re.sub(r"([A-Z])", r"_\1", scene).lower()
    backends = re.findall(r"ClassicBenchmark backend=(.+)", log)
    if len(backends) != 1:
        raise ValueError("expected one backend marker, rebuild unit_test_graphics")
    result = {"backend": backends[0].strip(), "assets": asset_hashes(scene), "frames": {}}
    if baseline:
        old = baseline[1]["scenes"][scene]
        if any(result[k] != old[k] for k in ("assets", "backend")):
            raise ValueError("assets or backend changed")
    for phase in PHASES:
        name = f"{tag}_{phase}.png"
        image = load_png(folder / name)
        if all(lo == hi for lo, hi in image.getextrema()):
            raise ValueError(f"uniform image: {name}")
        if result.setdefault("size", list(image.size)) != list(image.size):
            raise ValueError("resolution changed within run")
        frame = {"image": name, "sha256": digest(folder / name)}
        result["frames"][phase] = frame
        if baseline:
            ref = baseline[0] / scene / name
            if digest(ref) != old["frames"][phase]["sha256"]:
                raise ValueError(f"baseline checksum mismatch: {name}")
            original = load_png(ref)
            if original.size != image.size:
                raise ValueError(f"resolution mismatch: {name}")
            delta = ImageChops.difference(image, original)
            delta.save(folder / f"diff_{name}")
            stat = ImageStat.Stat(delta)
            frame["rgb_rmse_8bit"] = math.sqrt(sum(stat.sum2) / (3 * stat.count[0]))
            frame["max_channel_error"] = max(hi for _, hi in delta.getextrema())
    result["status"] = "captured"
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path, help="unit_test_graphics executable")
    parser.add_argument("--output", required=True, type=Path, help="new run directory")
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--scenes", choices=SCENES, nargs="+", default=SCENES[:2])
    group.add_argument("--all", action="store_true")
    parser.add_argument("--baseline", type=Path, help="prior complete run directory")
    parser.add_argument("--quality", action="store_true", help="SSIM, FLIP and HTML (requires baseline)")
    parser.add_argument("--timeout", type=int, default=180)
    args = parser.parse_args()
    if args.quality and not args.baseline:
        parser.error("--quality requires --baseline")
    if args.quality:
        from quality_report import classic_report
    scenes = SCENES if args.all else args.scenes
    if len(set(scenes)) != len(scenes) or args.timeout <= 0:
        parser.error("select unique scenes and a positive timeout")
    binary = args.binary.resolve(strict=True)
    out = args.output.resolve()
    baseline = None
    if args.baseline:
        previous = json.loads((args.baseline / "results.json").read_text(encoding="utf-8"))
        if (previous["schema"] != SCHEMA or previous["status"] != "complete"
                or not set(scenes).issubset(previous["scenes"])):
            parser.error("baseline must be complete and contain all selected scenes")
        baseline = (args.baseline.resolve(), previous)
    report = {"schema": SCHEMA, "binary_sha256": digest(binary), "status": "running",
              "requested": scenes, "scenes": {}}
    if baseline:
        report["baseline_sha256"] = digest(baseline[0] / "results.json")
    out.mkdir(parents=True)
    summary = out / "results.json"
    for scene in scenes:
        folder = out / scene
        folder.mkdir()
        env = dict(os.environ, EVENGINE_CLASSIC_BENCH_DIR=str(folder),
                   EVENGINE_DUMP_PHASES="0", EVENGINE_TEST_MANUAL_PREVIEW="0")
        for key in ("EVENGINE_TEST_VIEW_W", "EVENGINE_TEST_VIEW_H"):
            env.pop(key, None)
        command = [str(binary), rf"--testcase=^ClassicScenes\.{scene}\.flythroughConfigs$"]
        log_path = folder / "run.log"
        try:
            with log_path.open("wb") as log:
                subprocess.run(command, env=env, cwd=binary.parent, stdout=log,
                               stderr=subprocess.STDOUT, check=True, timeout=args.timeout)
            text = log_path.read_text(encoding="utf-8", errors="replace")
            if re.search(r"ClassicScenes\.\w+: missing ", text):
                entry = {"status": "missing_asset"}
            else:
                entry = collect(folder, scene, text, baseline)
        except (OSError, ValueError, KeyError, subprocess.SubprocessError) as exc:
            entry = {"status": "failed", "error": str(exc)}
        report["scenes"][scene] = entry
        print(scene, entry["status"], entry.get("error", ""), flush=True)
        summary.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    complete = all(r["status"] == "captured" for r in report["scenes"].values())
    report["status"] = "complete" if complete else "incomplete"
    summary.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    if complete and args.quality:
        classic_report(out, baseline[0])
    return 0 if complete else 1


if __name__ == "__main__":
    raise SystemExit(main())
