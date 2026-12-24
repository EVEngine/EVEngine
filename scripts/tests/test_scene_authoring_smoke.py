"""Ownership of the scene-authoring smoke's native child."""

from pathlib import Path
import subprocess
import sys
import unittest
from unittest.mock import Mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from scene_authoring_smoke import close_host


class SceneAuthoringHostTests(unittest.TestCase):
    def test_connection_close_error_still_reaps_a_stalled_host(self):
        client, process = Mock(), Mock()
        client.close.side_effect = RuntimeError("connection close")
        process.poll.return_value = None
        process.wait.side_effect = [subprocess.TimeoutExpired("fixture", 15), 0]
        with self.assertRaisesRegex(RuntimeError, "connection close"):
            close_host(process, client)
        process.terminate.assert_called_once()
        process.kill.assert_called_once()
        self.assertEqual(process.wait.call_count, 2)

    def test_already_exited_child_is_only_reaped(self):
        process = Mock()
        process.poll.return_value = 1
        close_host(process, None)
        process.terminate.assert_not_called()
        process.kill.assert_not_called()
        process.wait.assert_called_once_with(timeout=15)

    def test_real_owned_child_is_reaped(self):
        process = subprocess.Popen([sys.executable, "-c", "import time; time.sleep(60)"])
        try:
            close_host(process, None)
            self.assertIsNotNone(process.poll())
        finally:
            if process.poll() is None:
                process.kill()
                process.wait(timeout=15)


if __name__ == "__main__":
    unittest.main()
