"""Summarize frame intervals printed by examples/render-benchmark."""

import argparse
import json
import math
from pathlib import Path

import utf8_stdio


def summarize(text: str) -> dict:
    lines = text.splitlines()
    if lines.count("BENCH_DONE") != 1:
        raise ValueError("expected exactly one BENCH_DONE marker")
    done = lines.index("BENCH_DONE")
    if any(line.startswith(("BENCH_SUMMARY,", "BENCH_FRAME_MS,")) for line in lines[done + 1:]):
        raise ValueError("benchmark samples appear after completion")
    summaries = [line for line in lines[:done] if line.startswith("BENCH_SUMMARY,")]
    if summaries:
        if len(summaries) != 1:
            raise ValueError("expected exactly one BENCH_SUMMARY")
        fields = summaries[0].split(",")
        if len(fields) != 8:
            raise ValueError("invalid BENCH_SUMMARY field count")
        n, total, median, p99, maximum, over33, over50 = map(float, fields[1:])
        if not all(map(math.isfinite, (n, total, median, p99, maximum, over33, over50))):
            raise ValueError("invalid BENCH_SUMMARY values")
        if not all(value.is_integer() for value in (n, over33, over50)) or not 0 <= over50 <= over33 <= n:
            raise ValueError("invalid BENCH_SUMMARY counts")
        if n <= 0 or not 0 < median <= p99 <= maximum <= total:
            raise ValueError("invalid BENCH_SUMMARY intervals")
        return {
            "samples": int(n),
            "average_fps": 1000.0 * n / total,
            "median_ms": median,
            "p99_ms": p99,
            "max_ms": maximum,
            "over_33ms": int(over33),
            "over_50ms": int(over50),
        }
    lines = [line for line in lines[:done] if line.startswith("BENCH_FRAME_MS,")]
    if not lines:
        raise ValueError("expected frame samples and BENCH_DONE marker")
    values = [float(value) for line in lines for value in line.split(",")[1:]]
    if not values or any(not math.isfinite(value) or value <= 0 for value in values):
        raise ValueError("frame intervals must be finite and positive")
    ordered = sorted(values)
    total = sum(values)
    if not math.isfinite(total):
        raise ValueError("frame interval total must be finite")

    def percentile(p: float) -> float:
        return ordered[math.ceil(p * len(ordered)) - 1]

    return {
        "samples": len(values),
        "average_fps": 1000.0 * len(values) / total,
        "median_ms": percentile(0.5),
        "p99_ms": percentile(0.99),
        "max_ms": ordered[-1],
        "over_33ms": sum(value > 33.333 for value in values),
        "over_50ms": sum(value > 50.0 for value in values),
    }


if __name__ == "__main__":
    utf8_stdio.enable_utf8_stdio()
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    args = parser.parse_args()
    print(json.dumps(summarize(args.log.read_text(encoding="utf-8")), indent=2))
