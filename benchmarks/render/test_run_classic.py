import json
from pathlib import Path
import re
import sys
import tempfile
import unittest
from unittest.mock import patch

from PIL import Image

import run_classic as runner


class ClassicTests(unittest.TestCase):
    def test_case_inventory(self):
        source = next((runner.ROOT / "test/integration").rglob("*ClassicScenes_tests.cpp"))
        names = re.findall(r'TEST_CASE\("ClassicScenes\.(\w+)\.flythroughConfigs"\)', source.read_text())
        self.assertCountEqual(names, runner.SCENES)

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)

    def capture(self, name, *args, value=100):
        def render(command, *, env, stdout, **kwargs):
            folder = Path(env["EVENGINE_CLASSIC_BENCH_DIR"])
            self.assertRegex("ClassicScenes." + folder.name + ".flythroughConfigs",
                             command[1].split("=", 1)[1])
            if folder.name == "sponza":
                stdout.write(b"ClassicScenes.sponza: missing asset\n")
                return
            stdout.write(b"ClassicBenchmark backend=vulkan\n")
            for phase in runner.PHASES:
                image = Image.new("RGB", (2, 2))
                image.putpixel((0, 0), (value, value, value))
                image.save(folder / f"cornell_{phase}.png")

        out = self.root / name
        argv = ["run_classic", sys.executable, "--output", str(out), "--scenes", "cornell", *args]
        with patch.object(sys, "argv", argv), patch.object(runner.subprocess, "run", render):
            code = runner.main()
        data = json.loads((out / "results.json").read_text())
        self.assertEqual(code, int(data["status"] != "complete"))
        return data["scenes"]

    def test_diff_and_baseline_integrity(self):
        self.capture("first")
        args = ("--baseline", str(self.root / "first"))
        frames = self.capture("second", *args, value=110)["cornell"]["frames"]
        self.assertEqual(len(frames), 5)
        self.assertEqual(frames["ambient"]["rgb_rmse_8bit"], 5)
        self.assertTrue((self.root / "second/cornell/diff_cornell_ambient.png").exists())
        (self.root / "first/cornell/cornell_ambient.png").write_bytes(b"invalid")
        self.assertIn("checksum", self.capture("third", *args)["cornell"]["error"])

    def test_partial_and_empty(self):
        self.assertEqual(self.capture("missing", "sponza")["sponza"]["status"], "missing_asset")
        self.assertEqual(self.capture("black", value=0)["cornell"]["status"], "failed")
        with self.assertRaises(FileExistsError):
            self.capture("black")
