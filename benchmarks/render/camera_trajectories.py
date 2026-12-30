"""Capture the six camera fixtures and score engine-owned, frame-tagged GPU readbacks."""

import argparse
import csv
import hashlib
import json
from pathlib import Path
import subprocess
import platform

from PIL import Image, ImageChops

SCENARIOS = ("corner", "pillar", "boss", "orbit", "corridor", "wall")
TRAJECTORY_FRAMES = 121
RECOVERY_FRAMES = 60
FRAME_COUNT = TRAJECTORY_FRAMES + RECOVERY_FRAMES + 2


def primary(pixel, channel):
    return pixel[channel] > 60 and all(
        pixel[channel] > 2 * pixel[i] for i in range(3) if i != channel
    )


def measure(folder):
    with (folder / "frames.csv").open(encoding="utf-8") as stream:
        rows = list(csv.DictReader(stream))
    observations = []
    with (folder / "frames.rgba").open("rb") as raw:
        for row in rows:
            width, height = int(row["width"]), int(row["height"])
            data = raw.read(width * height * 4)
            if len(data) != width * height * 4:
                break
            frame = Image.frombytes("RGBA", (width, height), data)
            observed = sum(
                (1 << bit)
                for bit in range(8)
                if min(
                    frame.getpixel((int((bit * 8 + 4) * width / 640), int(4 * height / 360)))[:3]
                )
                > 180
            )
            anchors = {}
            for channel, name in enumerate(("head", "chest")):
                x, y = float(row[name + "_x"]), float(row[name + "_y"])
                anchors[name] = (
                    0.1 <= x <= 0.9
                    and 0.1 <= y <= 0.9
                    and primary(frame.getpixel((int(x * width), int(y * height))), channel)
                )
            # Both anatomical meshes constitute the complete target. Count ID pixels even
            # outside the safe area, independently of the two center-point tests.
            red, green, blue, _ = frame.split()
            visible = False
            for source, other in ((red, green), (green, red)):
                threshold = ImageChops.lighter(other, blue).point(
                    lambda v: min(255, max(60, 2 * v))
                )
                if ImageChops.subtract(source, threshold).getbbox():
                    visible = True
                    break
            observations.append(
                dict(
                    frame=int(row["frame"]),
                    captured_id=observed,
                    present_ns=int(row["present_ns"]),
                    **anchors,
                    visible=visible,
                    inside=bool(int(row["inside"])),
                    swept=bool(int(row["swept"])),
                    eye_error=float(row["eye_error"]),
                    boom=float(row["boom"]),
                    obstructed=bool(int(row["obstructed"])),
                )
            )
        trailing = bool(raw.read(1))
    return summarize(observations, trailing)


def summarize(observations, trailing=False):
    complete = (
        len(observations) == FRAME_COUNT
        and not trailing
        and all(o["frame"] == o["captured_id"] == n for n, o in enumerate(observations, 1))
    )
    known = hidden = longest_hidden = max_gap = 0
    path = observations[:TRAJECTORY_FRAMES]
    for before, after in zip(path, path[1:]):
        duration = after["present_ns"] - before["present_ns"]
        complete &= duration > 0
        max_gap = max(max_gap, duration)
        if before["head"] and before["chest"]:
            known += duration
        hidden = 0 if before["visible"] else hidden + duration
        longest_hidden = max(longest_hidden, hidden)
    total = path[-1]["present_ns"] - path[0]["present_ns"] if path else 0
    clipped = any(o["inside"] or o["swept"] for o in observations)
    recovery = observations[TRAJECTORY_FRAMES : TRAJECTORY_FRAMES + RECOVERY_FRAMES]
    distances = [o["eye_error"] for o in recovery]
    monotonic = all(b <= a + 0.002 for a, b in zip(distances, distances[1:]))
    recovered = bool(distances and monotonic and distances[-1] < 0.15)
    complete &= all(
        b["present_ns"] > a["present_ns"] for a, b in zip(observations, observations[1:])
    )
    controls = observations[TRAJECTORY_FRAMES + RECOVERY_FRAMES :]
    calibrated = len(controls) == 2 and all(
        controls[0][key] and not controls[1][key] for key in ("head", "chest", "visible")
    )
    complete &= calibrated
    fraction = known / total if complete and total > 0 else None
    status = "unknown"
    if complete:
        status = (
            "pass"
            if fraction >= 0.9 and longest_hidden <= 250_000_000 and not clipped and recovered
            else "fail"
        )
    return dict(
        status=status,
        gpu_controls_met=calibrated,
        frames_observed=len(observations),
        trajectory_frames=len(path),
        recovery_frames=len(recovery),
        safe_visible_fraction=fraction,
        camera_crossing=clipped,
        recovery_met=recovered if complete else None,
        longest_hidden_ms=longest_hidden / 1e6 if complete else None,
        max_capture_gap_ms=max_gap / 1e6,
        capture_cadence_met=complete and max_gap <= 50_000_000,
        observations=observations,
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--backend", choices=("vulkan", "webgpu"), required=True)
    args = parser.parse_args()
    binary = args.binary.resolve(strict=True)
    args.output.mkdir(parents=True, exist_ok=False)
    with binary.open("rb") as stream:
        digest = hashlib.file_digest(stream, "sha256").hexdigest()
    manifest = dict(
        schema="evengine.camera-trajectories",
        version=1,
        expected_backend=args.backend,
        binary_sha256=digest,
        platform=platform.platform(),
        simulated_hz=60,
        path_frames=TRAJECTORY_FRAMES,
        recovery_frames=RECOVERY_FRAMES,
    )
    (args.output / "manifest.json").write_text(json.dumps(manifest, indent=2), encoding="utf-8")
    results = {}
    for scenario in SCENARIOS:
        directory = args.output / scenario
        try:
            with (args.output / (scenario + ".log")).open("wb") as log:
                subprocess.run(
                    [binary, "camera-trajectory", scenario, directory.resolve()],
                    stdout=log,
                    stderr=subprocess.STDOUT,
                    timeout=180,
                    check=True,
                )
            backend = (directory / "backend.txt").read_text(encoding="utf-8").strip()
            if backend != args.backend:
                raise ValueError(f"expected {args.backend}, observed {backend}")
            result = measure(directory)
        except (OSError, ValueError, KeyError, subprocess.SubprocessError) as error:
            results[scenario] = {"status": "unknown", "reason": str(error)}
            continue
        (directory / "observations.json").write_text(
            json.dumps(result.pop("observations")), encoding="utf-8"
        )
        result["backend"] = backend
        results[scenario] = result
    (args.output / "report.json").write_text(json.dumps(results, indent=2), encoding="utf-8")
    print(json.dumps(results, indent=2))
    return int(
        any(r["status"] != "pass" or not r.get("capture_cadence_met") for r in results.values())
    )


if __name__ == "__main__":
    raise SystemExit(main())
