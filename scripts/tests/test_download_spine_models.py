"""Interrupted asset transfers must never become reusable installed files."""

import io
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import asset_download
import download_gltf_model
import download_spine_models as downloader  # noqa: E402


class SpineDownloadTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.target = self.root / "model.png"

    def response(self, data, length):
        response = io.BytesIO(data)
        response.headers = {"Content-Length": str(length)}
        return patch.object(asset_download.urllib.request, "urlopen", return_value=response)

    def test_short_response_is_not_cached_and_next_attempt_can_succeed(self):
        with self.response(b"partial", 20):
            self.assertFalse(downloader.fetch("https://fixture/model", str(self.target), None))
        self.assertEqual(list(self.root.iterdir()), [])
        with self.response(b"complete", 8):
            self.assertTrue(downloader.fetch("https://fixture/model", str(self.target), None))
        self.assertEqual(self.target.read_bytes(), b"complete")

    def test_failed_replacement_preserves_existing_file(self):
        self.target.write_bytes(b"old")
        with self.response(b"short", 5):
            self.assertFalse(downloader.fetch("https://fixture/model", str(self.target), 9))
        self.assertEqual(self.target.read_bytes(), b"old")
        self.assertEqual(list(self.root.iterdir()), [self.target])

    def test_missing_license_prevents_completion_marker(self):
        with patch.object(downloader, "out_root", return_value=str(self.root)), \
             patch.object(downloader, "fetch", side_effect=lambda url, path, size: not path.endswith("license.txt")):
            self.assertEqual(downloader.main(), 1)
        self.assertFalse((self.root / ".downloaded").exists())

    def test_gltf_listing_uses_atomic_download_and_rejects_incomplete_response(self):
        self.target.write_bytes(b"old")
        listing = [{"type": "file", "name": self.target.name, "size": 9}]
        with self.response(b"short", 9), self.assertRaisesRegex(ValueError, "incomplete download"):
            download_gltf_model.install(self.root, "https://fixture", listing, "test")
        self.assertEqual(self.target.read_bytes(), b"old")
        self.assertEqual(list(self.root.iterdir()), [self.target])
        with self.response(b"completed", 9):
            download_gltf_model.install(self.root, "https://fixture", listing, "test")
        self.assertEqual(self.target.read_bytes(), b"completed")

    def test_gltf_cached_file_does_not_fetch_again(self):
        self.target.write_bytes(b"complete")
        with patch.object(asset_download.urllib.request, "urlopen") as request:
            download_gltf_model.install(
                self.root, "https://fixture",
                [{"type": "file", "name": self.target.name, "size": 8}], "test")
        request.assert_not_called()


if __name__ == "__main__":
    unittest.main()
