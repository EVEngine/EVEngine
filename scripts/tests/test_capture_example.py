"""Capture publication and child ownership independent of a graphics device."""

from contextlib import redirect_stdout
import io
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import capture_example


class CaptureTests(unittest.TestCase):
    def test_publication_requires_own_marker_decoded_png_and_success(self):
        for mode in ("success", "stale-marker", "invalid-image", "runtime-error", "nonzero", "timeout"):
            with self.subTest(mode=mode), tempfile.TemporaryDirectory() as temporary:
                directory = Path(temporary)
                (directory / "main.nut").write_text("", encoding="utf-8")
                engine = directory / "eve"
                engine.touch()
                output = directory / "previous.png"
                output.write_bytes(b"previous capture")
                process = mock.Mock()
                process.returncode = 7 if mode == "nonzero" else 0
                process.poll.return_value = None if mode == "timeout" else process.returncode
                if mode == "timeout":
                    process.wait.side_effect = [subprocess.TimeoutExpired("eve", 30), 0]

                def launch(arguments, **kwargs):
                    root = Path(arguments[3]).read_text(encoding="utf-8")
                    literal = re.search(r"capture_path <- (.*);", root).group(1)
                    candidate = Path(json.loads(literal))
                    if mode == "invalid-image":
                        candidate.write_bytes(b"not a png")
                    else:
                        Image.new("RGB", (2, 2), "blue").save(candidate)
                    marker = output if mode == "stale-marker" else candidate
                    kwargs["stdout"].write("CAPTURED " + marker.as_posix() + "\n")
                    if mode == "runtime-error":
                        kwargs["stdout"].write("frame error: simulated failure\n")
                    return process

                with mock.patch.object(capture_example.subprocess, "Popen", side_effect=launch), redirect_stdout(io.StringIO()):
                    if mode == "success":
                        capture_example.capture(directory, output, engine, frames=1)
                        with Image.open(output) as image:
                            self.assertEqual(image.size, (2, 2))
                    else:
                        with self.assertRaises((RuntimeError, OSError, subprocess.TimeoutExpired)):
                            capture_example.capture(directory, output, engine, frames=1)
                        self.assertEqual(output.read_bytes(), b"previous capture")
                self.assertFalse(list(directory.glob(".eve-capture-*")))
                if mode == "timeout":
                    process.kill.assert_called_once()
                    self.assertEqual(process.wait.call_count, 2)
                else:
                    process.kill.assert_not_called()


if __name__ == "__main__":
    unittest.main()
