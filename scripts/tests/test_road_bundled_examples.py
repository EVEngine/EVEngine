"""Inventory identity cannot be replaced by a matching record count."""

from argparse import Namespace
import io
import json
from pathlib import Path
import sys
import tarfile
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from road_bundled_examples import publish


class BundledInventoryTests(unittest.TestCase):
    def test_duplicate_or_empty_inventory_cannot_publish(self):
        for scenes in ([], ["a.unity", "a.unity"]):
            with self.subTest(scenes=scenes), tempfile.TemporaryDirectory() as temporary:
                root = Path(temporary)
                package = root / "scenes.tar.gz"
                with tarfile.open(package, "w:gz") as archive:
                    for index, scene in enumerate(["a.unity", "b.unity"] if scenes else []):
                        for name, data in (("pathname", scene.encode()), ("asset", b"scene")):
                            member = tarfile.TarInfo(f"{index}/{name}")
                            member.size = len(data)
                            archive.addfile(member, io.BytesIO(data))
                for index, scene in enumerate(scenes):
                    directory = root / str(index)
                    directory.mkdir()
                    (directory / "evidence.json").write_text(json.dumps({"scene": scene}), encoding="utf-8")
                gallery = root / "gallery"
                with self.assertRaisesRegex(ValueError, "exactly one"):
                    publish(Namespace(package=package, root=root, gallery=gallery))
                self.assertFalse(gallery.exists())


if __name__ == "__main__":
    unittest.main()
