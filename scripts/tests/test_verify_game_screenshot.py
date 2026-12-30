import importlib.util
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from PIL import Image

ROOT = Path(__file__).resolve().parents[2]


class ScreenshotTests(unittest.TestCase):
    def test_decode_and_dimensions(self):
        def load(name, path):
            spec = importlib.util.spec_from_file_location(name, path)
            module = importlib.util.module_from_spec(spec)
            spec.loader.exec_module(module)
            return module

        client = load("input_receipt", ROOT / "tools/whitebox-playtest/whitebox_playtest/mcp_client.py")
        with patch.dict(sys.modules, input_receipt=client):
            verify = load("verify_game", ROOT / "cmake/sdk/verify_game.py").verify_screenshot
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "image.png"
            Image.new("RGB", (3, 2)).save(path)
            verify(path, 3, 2)
            with self.assertRaisesRegex(ValueError, "dimensions"):
                verify(path, 2, 3)
            path.write_bytes(path.read_bytes()[:8])
            with self.assertRaisesRegex(ValueError, "invalid screenshot"):
                verify(path, 3, 2)
