"""Exercise scene authoring through the same command agents use to edit Afterstorm."""

import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest


EXAMPLE = Path(__file__).resolve().parents[2] / "examples" / "afterstorm"


class AfterstormServicePointTest(unittest.TestCase):
    def setUp(self):
        self.scratch = tempfile.TemporaryDirectory()
        self.addCleanup(self.scratch.cleanup)
        self.document = Path(self.scratch.name) / "service-point.json"
        self.tool = self.document.with_name("service_point.py")
        for path in (self.tool, self.document):
            shutil.copyfile(EXAMPLE / path.name, path)

    def command(self, *args):
        return subprocess.run([sys.executable, self.tool, *args], capture_output=True, encoding="utf-8", check=False)

    def test_valid_edit_is_visible_to_next_query(self):
        changed = self.command("generator", "--set", "680", "385")
        self.assertEqual(changed.returncode, 0, changed.stderr)
        queried = self.command("generator")
        self.assertEqual(queried.returncode, 0, queried.stderr)
        self.assertEqual(json.loads(queried.stdout)["value"]["point"], {"x": 680, "y": 385})

    def test_invalid_edit_preserves_exact_file(self):
        original = self.document.read_bytes()
        for target, x, y in [("unknown", "695", "395"), ("generator", "695", "315"), ("generator", "nan", "395")]:
            with self.subTest(target=target, x=x, y=y):
                rejected = self.command(target, "--set", x, y)
                self.assertNotEqual(rejected.returncode, 0)
                self.assertFalse(json.loads(rejected.stderr)["ok"])
                self.assertEqual(self.document.read_bytes(), original)
