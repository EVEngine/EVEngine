import importlib.util
import sys
import tempfile
import unittest
from pathlib import Path


SCRIPT = Path(__file__).parents[1] / "analyze_build.py"
# Loading a script by path bypasses the normal sys.path entry for its directory,
# so its own sibling imports (utf8_stdio) only resolve if the test puts that
# directory on sys.path itself.
sys.path.insert(0, str(SCRIPT.parent))
SPEC = importlib.util.spec_from_file_location("analyze_build", SCRIPT)
MODULE = importlib.util.module_from_spec(SPEC)
assert SPEC.loader is not None
sys.modules[SPEC.name] = MODULE
SPEC.loader.exec_module(MODULE)



class BuildAnalysisTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)

    def test_reports_header_fanout_templates_and_objects(self):
        tmp_path = self.root
        source = tmp_path / "repo"
        engine = source / "src" / "engine"
        build = source / "build" / "linux-debug"
        (engine / "common").mkdir(parents=True)
        build.mkdir(parents=True)

        (engine / "common" / "Box.h").write_text(
            "#pragma once\ntemplate <class T> struct Box { T value; };\n", encoding="utf-8"
        )
        (engine / "One.cpp").write_text('#include "common/Box.h"\n', encoding="utf-8")
        (engine / "Two.cpp").write_text('#include "common/Box.h"\n', encoding="utf-8")
        (build / "One.cpp.o").write_bytes(b"x" * 1024)

        headers = MODULE.direct_header_metrics(source)
        objects = MODULE.object_metrics(build)

        assert headers[0].path == "src/engine/common/Box.h"
        assert headers[0].fanout == 2
        assert headers[0].templates == 1
        assert objects[0][0] == 1024


    def test_ignores_literal_includes_and_resolves_local_headers_first(self):
        tmp_path = self.root
        engine = tmp_path / "src/engine"
        local = engine / "local"
        local.mkdir(parents=True)
        (engine / "Box.h").write_text("global\n", encoding="utf-8")
        content = b'// template <class Fake>\r\ntemplate <class T> struct Box {};\r\n'
        (local / "Box.h").write_bytes(content)
        (local / "Use.cpp").write_text('''
    /* #include "Box.h" */
    const char *fake = R"(
    #include <Box.h>
    )";
    # /* comment */ include "Box.h"
    #include "Box.h"
    ''', encoding="utf-8")
        headers = MODULE.direct_header_metrics(tmp_path)
        assert len(headers) == 1
        assert headers[0].path == "src/engine/local/Box.h"
        assert headers[0].fanout == 1
        assert headers[0].templates == 1
        assert headers[0].bytes == len(content)
        assert headers[0].lines == 2
