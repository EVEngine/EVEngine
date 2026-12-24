"""Check named and legacy mouse inputs across the MCP and script boundaries."""

import argparse
from pathlib import Path
import tempfile
import time

from check_installed_starters import McpError, runtime

GAME = """
local names = ["left", "right", "middle", "x1", "x2"];
local mask = -1;
eve_init = function() {
    try { mouse.isDown("rihgt"); }
    catch (e) { print("bad name rejected: " + e); }
};
eve_update = function(dt) {
    local held = 0, legacy = 0, edges = 0, legacyEdges = 0;
    foreach(i, name in names) {
        if(mouse.isDown(name)) held += 1 << i;
        if(mouse.isDown(i+1)) legacy += 1 << i;
        if(mouse.pressCount(name) == 1) edges += 1 << i;
        if(mouse.pressCount(i+1) == 1) legacyEdges += 1 << i;
    }
    if(held != mask || edges) {
        print(format("button sample %d %d %d %d!", held, legacy, edges, legacyEdges));
        mask = held;
    }
};
"""


def check(exe, port):
    with tempfile.TemporaryDirectory() as tmp:
        project = Path(tmp)
        log = project / "run.log"
        (project / "config.nut").write_text(
            'config = {title="Pointer test", width=160, height=120, modules=["win","mouse"]};',
            encoding="utf-8",
        )
        (project / "main.nut").write_text(GAME, encoding="utf-8")
        with runtime(exe, project, log, port) as call:
            def expect(marker, offset):
                deadline = time.monotonic() + 5
                while time.monotonic() < deadline:
                    if marker in log.read_text(encoding="utf-8")[offset:]:
                        return
                    time.sleep(0.025)
                raise AssertionError(f"missing {marker}: {log.read_text(encoding='utf-8')[-1800:]}")

            def send(button, down):
                return call("eve_input_batch", {"actions": [
                    {"op": "mouse_button", "button": button, "down": down}
                ]})

            expect("bad name rejected:", 0)
            expect("button sample 0 0 0 0!", 0)
            for i, (name, old_mcp) in enumerate(zip(
                ("left", "right", "middle", "x1", "x2"), (1, 3, 2, 4, 5), strict=True
            )):
                bit = 1 << i
                for button in (name, old_mcp):
                    for down, expected in [(True, bit), (False, 0)]:
                        offset = len(log.read_text(encoding="utf-8"))
                        send(button, down)
                        expect("button sample " + " ".join([str(expected)] * 4) + "!", offset)
            try:
                result = send("rihgt", True)
            except McpError as error:
                assert "unknown mouse button" in str(error), error
            else:
                assert not result["ok"] and "unknown mouse button" in str(result), result


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("eve", type=Path)
    parser.add_argument("--port", type=int, default=19243)
    args = parser.parse_args()
    check(args.eve.resolve(), args.port)
    print("Five named buttons, legacy indices, and invalid names passed.")
