"""A benchmark summary must describe one completed, internally consistent run."""

from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from summarize_render_benchmark import summarize


class RenderBenchmarkSummaryTests(unittest.TestCase):
    def test_summary_and_raw_samples_agree(self):
        raw = summarize("BENCH_FRAME_MS,10,40\nBENCH_FRAME_MS,60\nBENCH_DONE\n")
        compact = summarize("BENCH_SUMMARY,3,110,40,60,60,2,1\nBENCH_DONE\n")
        self.assertEqual(raw, compact)

    def test_rejects_inconsistent_or_nonfinite_summary(self):
        valid = [3, 110, 40, 60, 60, 2, 1]
        changes = [(0, 1.5), (0, 0), (1, 50), (2, -1), (2, 61), (3, 70),
                   (5, -1), (5, 4), (5, .5), (6, 3), (6, float("nan")), (1, float("inf"))]
        for index, value in changes:
            fields = valid.copy()
            fields[index] = value
            with self.subTest(index=index, value=value), self.assertRaises(ValueError):
                summarize("BENCH_SUMMARY," + ",".join(map(str, fields)) + "\nBENCH_DONE\n")

    def test_rejects_combined_incomplete_and_overflowed_runs(self):
        valid = "BENCH_SUMMARY,3,110,40,60,60,2,1\n"
        for text in (valid + "NOT_BENCH_DONE", valid + "BENCH_DONE\nBENCH_DONE",
                     valid + valid + "BENCH_FRAME_MS,1\nBENCH_DONE",
                     "BENCH_DONE\nBENCH_FRAME_MS,1", "BENCH_FRAME_MS,1e308,1e308\nBENCH_DONE"):
            with self.subTest(text=text), self.assertRaises(ValueError):
                summarize(text)


if __name__ == "__main__":
    unittest.main()
