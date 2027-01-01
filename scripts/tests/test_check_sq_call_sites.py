"""Keep the manual sq_call inventory limited to actual source tokens."""

from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from check_sq_call_sites import scan


class SqCallSiteTests(unittest.TestCase):
    def test_scan_uses_real_call_tokens_and_excludes_the_canonical_wrapper(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory) / "src"
            wrapper = root / "engine/common/SquirrelBinding.h"
            wrapper.parent.mkdir(parents=True)
            wrapper.write_text("sq_call(vm, 1, 0, 1);", encoding="utf-8")
            (root / "Module.cpp").write_text(
                'int x; // sq_call(vm, 1, 0, 1)\n'
                'auto example = R"(sq_call(vm, 1, 0, 1))";\n'
                '/* comment */ sq_call(vm, 2, 0, 1);\n'
                'sq_call\n(vm, 3, 0, 1);\n',
                encoding="utf-8",
            )
            self.assertEqual(
                [site.split("|", 1)[1] for site in scan(root)],
                ["/* comment */ sq_call(vm, 2, 0, 1);|1", "sq_call (vm, 3, 0, 1);|1"],
            )
