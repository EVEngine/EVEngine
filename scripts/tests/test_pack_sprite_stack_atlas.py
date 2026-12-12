"""Sprite-stack packing preserves decoded pixels and layer ordering."""

import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import pack_sprite_stack_atlas as atlas  # noqa: E402


class SpriteStackAtlasTests(unittest.TestCase):
    def test_gray_alpha_and_palette_decode_to_rgba(self):
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "layer.png"
            Image.new("LA", (1, 1), (72, 128)).save(path)
            self.assertEqual(atlas.read_png(path), (1, 1, bytes((72, 72, 72, 128))))
            palette = Image.new("P", (1, 1))
            palette.putpalette([12, 34, 56] + [0] * 765)
            palette.save(path, transparency=0)
            self.assertEqual(atlas.read_png(path), (1, 1, bytes((12, 34, 56, 0))))

    def test_cli_packs_horizontal_layers_and_preserves_output_on_size_mismatch(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            first, second = root / "first.png", root / "second.png"
            output, manifest = root / "atlas.png", root / "atlas.json"
            Image.new("RGBA", (2, 3), (10, 20, 30, 40)).save(first)
            Image.new("RGBA", (2, 3), (50, 60, 70, 80)).save(second)
            command = [sys.executable, atlas.__file__, str(first), str(second),
                       "-o", str(output), "--json", str(manifest)]
            subprocess.run(command, check=True, capture_output=True)
            with Image.open(output) as image:
                self.assertEqual(image.size, (4, 3))
                self.assertEqual(image.getpixel((0, 2)), (10, 20, 30, 40))
                self.assertEqual(image.getpixel((3, 2)), (50, 60, 70, 80))
            self.assertEqual(json.loads(manifest.read_text(encoding="utf-8"))["layers"], 2)
            previous = output.read_bytes()
            Image.new("RGBA", (3, 3)).save(second)
            rejected = subprocess.run(command, check=False, capture_output=True)
            self.assertNotEqual(rejected.returncode, 0)
            self.assertEqual(output.read_bytes(), previous)


if __name__ == "__main__":
    unittest.main()
