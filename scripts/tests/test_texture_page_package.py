"""Page-package corruption and publication tests."""
import json
import sys
from pathlib import Path
import tempfile
import unittest
from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from cook_texture_pages import HEADER, MAGIC, cook, validate


class TexturePagePackageTests(unittest.TestCase):
    def test_deterministic_roundtrip_and_corruption(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            source, first, second = root / 'in.png', root / 'a.evtp', root / 'b.evtp'
            Image.new('RGBA', (8, 8), (32, 64, 128, 255)).save(source)
            cook(source, first, 4, 1)
            cook(source, second, 4, 1)
            self.assertEqual(first.read_bytes(), second.read_bytes())
            index = validate(first)
            self.assertEqual(index['mips'], 4)
            data = bytearray(first.read_bytes())
            data[-1] ^= 1
            second.write_bytes(data)
            with self.assertRaises(ValueError):
                validate(second)
            second.write_bytes(first.read_bytes()[:-1])
            with self.assertRaises(ValueError):
                validate(second)
            second.write_bytes(first.read_bytes() + b'x')
            with self.assertRaises(ValueError):
                validate(second)

    def test_invalid_admission_preserves_destination(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            target = root / 'existing.evtp'
            target.write_bytes(b'previous')
            with self.assertRaises(ValueError):
                cook(root / 'missing.png', target, 3, 0)
            self.assertEqual(target.read_bytes(), b'previous')

    def test_rejects_unknown_and_truncated_headers(self):
        with tempfile.TemporaryDirectory() as directory:
            target = Path(directory) / 'bad.evtp'
            for data in (b'', b'EVTPKG01', b'x' * 20):
                target.write_bytes(data)
                with self.assertRaises(ValueError):
                    validate(target)

    def test_required_features_and_huge_geometry_rejected(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            source, target = root / 'in.png', root / 'a.evtp'
            Image.new('RGBA', (4, 4), (32, 64, 128, 255)).save(source)
            cook(source, target, 4, 1)
            original = target.read_bytes()
            _, _, length = HEADER.unpack(original[:HEADER.size])
            index = json.loads(original[HEADER.size:HEADER.size + length])
            payload = original[HEADER.size + length:]
            for changes in ({'requiredFeatures': ['unknown']},
                            {'width': 268435456, 'height': 1},
                            {'mips': 999}):
                changed = dict(index, **changes)
                encoded = json.dumps(changed).encode('utf-8')
                target.write_bytes(HEADER.pack(MAGIC, 1, len(encoded)) + encoded + payload)
                with self.assertRaises(ValueError):
                    validate(target)

    def test_checked_in_runtime_fixture_matches_cooker(self):
        fixture = Path(__file__).resolve().parents[2] / 'test/assets/texture-pages/linear.evtp'
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            source, package = root / 'linear.png', root / 'linear.evtp'
            Image.new('RGBA', (8, 8), (32, 64, 128, 255)).save(source)
            cook(source, package, 4, 1)
            self.assertEqual(package.read_bytes(), fixture.read_bytes())
            self.assertEqual(validate(fixture)['width'], 8)

    def test_rejects_partial_mip_zero_pages(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            source = root / 'partial.png'
            Image.new('RGBA', (9, 7)).save(source)
            with self.assertRaises(ValueError):
                cook(source, root / 'out.evtp', 4, 1)

    def test_colored_gpu_fixture_matches_cooker(self):
        fixture = Path(__file__).resolve().parents[2] / 'test/assets/texture-pages/colors.evtp'
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            image = Image.new('RGBA', (8, 4), (255, 0, 0, 255))
            image.paste((0, 255, 0, 255), (4, 0, 8, 4))
            image.save(root / 'colors.png')
            cook(root / 'colors.png', root / 'colors.evtp', 4, 1)
            self.assertEqual((root / 'colors.evtp').read_bytes(), fixture.read_bytes())
