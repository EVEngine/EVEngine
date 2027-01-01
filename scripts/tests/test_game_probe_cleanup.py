"""Shell probes own their engine process even when the Python check fails."""

import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]


class GameProbeCleanupTests(unittest.TestCase):
    def test_relative_engine_and_failed_check_reap_owned_process(self):
        bash = shutil.which("bash")
        self.assertIsNotNone(bash, "The repository shell probes require Bash")
        for script in ("test_devlab.sh", "verify_arpg_loop.sh"):
            with self.subTest(script=script), tempfile.TemporaryDirectory() as temporary:
                directory = Path(temporary)
                binary = directory / "fake engine"
                stopped = directory / "stopped"
                binary.write_text(
                    '#!/usr/bin/env bash\n'
                    'trap \'printf stopped > "$PROBE_STOPPED"; exit 0\' TERM\n'
                    'echo "MCP listening on 127.0.0.1:7530"\n'
                    'echo "hot-reload: watching"\n'
                    'while true; do sleep 1; done\n', encoding="utf-8")
                binary.chmod(0o755)
                checker = directory / "python3"
                checker.write_text('#!/usr/bin/env bash\nexit 7\n', encoding="utf-8")
                checker.chmod(0o755)
                environment = dict(os.environ, MCP_PORT="7530",
                                   PROBE_STOPPED=stopped.as_posix(),
                                   EVIDENCE_DIR=(directory / "evidence").as_posix())
                environment["PATH"] = str(directory) + os.pathsep + environment["PATH"]
                result = subprocess.run(
                    [bash, (ROOT / "scripts" / script).as_posix(), "./fake engine"],
                    cwd=directory, env=environment, capture_output=True,
                    encoding="utf-8", timeout=15, check=False)
                self.assertEqual(result.returncode, 7, result.stdout + result.stderr)
                self.assertEqual(stopped.read_text(encoding="utf-8"), "stopped")


if __name__ == "__main__":
    unittest.main()
