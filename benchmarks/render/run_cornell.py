"""Run EVEngine's Cornell calibration, gate on visibility, and compare flat colors."""
import argparse
import json
from pathlib import Path
import subprocess

import numpy as np

from check_visibility import check
from cornell_reference import fixture
from quality_report import measure, write_html
from run_classic import digest, load_png


def compare(scene, reference, capture, engine):
    image = capture / f"{engine}.png"
    ids = capture / f"{engine}_ids.png"
    visibility = check(scene, load_png(ids))
    result = {"visibility": visibility, "engine": engine, "id_sha256": digest(ids),
              "capture_sha256": digest(image)}
    if visibility["passed"]:
        result.update(measure(load_png(reference), load_png(image), capture / "flip.png"))
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("reference", type=Path, help="cornell_reference.py output directory")
    parser.add_argument("output", type=Path)
    parser.add_argument("--godot", type=Path, help="optional Godot executable for a fresh paired run")
    parser.add_argument("--quality-suite", action="store_true", help="capture Q01-Q08 on EVEngine")
    args = parser.parse_args()
    scene_file = args.reference.resolve() / "scene.json"
    data = json.loads(scene_file.read_text(encoding="utf-8"))
    if data != fixture():
        parser.error("scene.json does not match the current Cornell fixture")
    out = args.output.resolve()
    out.mkdir(parents=True)
    for name in ("scene.json", "albedo.png", "reference.json"):
        (out / name).write_bytes((scene_file.parent / name).read_bytes())
    reference = out / "albedo.png"
    summary = {"protocol": data["protocol"], "scene_sha256": digest(out / "scene.json"),
               "reference_sha256": digest(reference), "status": "running", "runs": {}}
    summary_path = out / "results.json"
    commands = {"evengine": [str(args.binary.resolve(strict=True)), "quality" if args.quality_suite else "cornell",
                             str(out / "scene.json"), str(out / "evengine")]}
    if args.godot:
        godot = out / "godot"
        godot.mkdir()
        project = Path(__file__).resolve().parent / "adapters/godot"
        commands["godot"] = [str(args.godot.resolve(strict=True)), "--path", str(project),
                             "--audio-driver", "Dummy", "--script", "capture.gd", "--",
                             str(out / "scene.json"), str(godot / "godot.png"), str(godot / "godot_ids.png")]
    rows = []
    for engine, command in commands.items():
        log = out / f"{engine}.log"
        capture = out / engine
        run = {"binary_sha256": digest(Path(command[0])), "command": command, "status": "failed"}
        summary["runs"][engine] = run
        try:
            with log.open("wb") as stream:
                subprocess.run(command, check=True, timeout=180, stdout=stream, stderr=subprocess.STDOUT)
            run.update(compare(data, reference, capture, engine))
            if run["visibility"]["passed"]:
                if engine == "evengine" and args.quality_suite:
                    from quality_suite import publish
                    run["response_checks"] = publish(data, capture, run)
                run["status"] = "measured"
                label = f"{engine} · 编号不一致 {run['visibility']['mismatch_pixels']} 像素"
                rows.append((label, reference, capture / f"{engine}.png", capture / "flip.png", run))
            else:
                run["status"] = "visibility_failed"
        except (OSError, ValueError, subprocess.SubprocessError) as error:
            run["error"] = str(error)
        print(engine, run["status"], log)
        summary_path.write_text(json.dumps(summary, indent=2), encoding="utf-8")
    complete = len(rows) == len(commands)
    if complete and args.godot:
        ev = out / "evengine/evengine.png"
        gd = out / "godot/godot.png"
        heat = out / "pair_flip.png"
        a, b = load_png(ev), load_png(gd)
        diff = np.abs(np.asarray(a, dtype=np.int16) - np.asarray(b, dtype=np.int16))
        pair = measure(a, b, heat)
        pair["different_pixels"] = int(np.any(diff, axis=2).sum())
        pair["max_channel_error"] = int(diff.max())
        summary["evengine_vs_godot"] = pair
        label = (f"Godot 与 EVEngine 直接对照 · {pair['different_pixels']} 像素有差异 · "
                 f"最大通道差 {pair['max_channel_error']}/255")
        rows.append((label, gd, ev, heat, pair))
    if complete:
        write_html(out, rows, "Cornell v1 · Mitsuba 反照率与无光照输出")
    summary["status"] = "complete" if complete else "incomplete"
    summary_path.write_text(json.dumps(summary, indent=2), encoding="utf-8")
    if complete and args.quality_suite:
        if not all(summary["runs"]["evengine"]["response_checks"].values()):
            print("Captured all stages. Review response checks in evengine/quality.json")
            return 2
    return int(not complete)


if __name__ == "__main__":
    raise SystemExit(main())
