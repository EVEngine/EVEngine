"""Check named and legacy mouse inputs across the MCP and script boundaries."""

import argparse
import json
from pathlib import Path
import tempfile
import time

from PIL import Image

from check_installed_starters import McpError, runtime

GAME = """
local names = ["left", "right", "middle", "x1", "x2"];
local mask = -1, dragFrames = 0;
gameState <- { held = 0 };
eve_init = function() {
    foreach (wide in [4294967297, -4294967295]) {
        local rejected = false;
        try { mouse.isDown(wide); }
        catch (e) { rejected = true; }
        if (!rejected) throw "out-of-range mouse button accepted";
    }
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
    gameState.held = held;
    if(mouse.isDown("right")) {
        dragFrames++;
        local dx = mouse.getMovementX();
        if(dx == 60) print(format("drag at held frame %d!", dragFrames));
    } else if(dragFrames) {
        print(format("released after %d held frames!", dragFrames));
        dragFrames = 0;
    }
    if(held != mask || edges) {
        print(format("button sample %d %d %d %d!", held, legacy, edges, legacyEdges));
        mask = held;
    }
};
eve_render = function() {
    gfx.clear();
    local red = gameState.held == 2 ? 1.0 : 0.0;
    gfx.drawSolidRect(0.0, 0.0, 160.0, 120.0, red, 1.0-red, 0.0, 1.0);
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
        contract = {"schemaId": "evengine.game-agent-contract", "schemaVersion": 1,
                    "id": "mouse-test", "entry": "main.nut", "actions": {"source": "script-map", "map": []},
                    "observations": [{"id": "buttons", "kind": "script-root", "path": "gameState", "fields": ["held"]}]}
        (project / "game.agent.json").write_text(json.dumps(contract), encoding="utf-8")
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
            down = {"op": "mouse_button", "button": "right", "down": True}
            up = {**down, "down": False}
            offset = len(log.read_text(encoding="utf-8"))
            for invalid in ({"op": "mouse_button", "button": "rihgt"},
                            {"op": "key", "key": "not-an-SDL-key"},
                            {"op": "wait", "frames": "two"}):
                try:
                    call("eve_input_batch", {"actions": [down, invalid]})
                except McpError as error:
                    assert "actions[1]" in str(error), error
                else:
                    raise AssertionError("invalid action accepted")
            reply = call("eve_input_batch", {"actions": [
                {"op": "wait", "frames": 0}, down, {"op": "wait", "frames": 2},
                {"op": "mouse_move", "dx": 60}, {"op": "wait", "frames": 1}, up,
            ], "waitFrames": 2})
            assert reply["status"] == "pending" and reply["injected"] == 1, reply
            batch_id = reply["id"]
            deadline = time.monotonic() + 5
            while reply["status"] == "pending" and time.monotonic() < deadline:
                reply = call("eve_input_poll", {"id": batch_id})
            assert reply["status"] == "ready" and reply["ok"] and reply["injected"] == 3, reply
            expect("drag at held frame 3!", offset)
            expect("released after 3 held frames!", offset)
            assert log.read_text(encoding="utf-8")[offset:].count("button sample 2 2 2 2!") == 1
            capture_path = project / "after-input.png"
            reply = call("eve_input_batch", {"actions": [up], "capture": True, "capturePath": str(capture_path)})
            assert reply["status"] == "pending" and reply["waitFrames"] >= 1, reply
            deadline = time.monotonic() + 5
            while reply["status"] == "pending" and time.monotonic() < deadline:
                reply = call("eve_input_poll", {"id": reply["id"]})
            assert reply["ok"] and reply["captured"] and capture_path.read_bytes().startswith(b"\x89PNG"), reply
            assert reply["gameplayResponse"] == "unobserved" and reply["frameId"] is None, reply
            assert "eve_input_poll" not in reply.get("nextTools", []), reply
            failed = call("eve_input_batch", {"actions": [up], "capture": True, "capturePath": str(project)})
            deadline = time.monotonic() + 5
            while failed["status"] == "pending" and time.monotonic() < deadline:
                failed = call("eve_input_poll", {"id": failed["id"]})
            assert failed["status"] == "ready" and not failed["ok"] and failed["injected"] == 1, failed
            assert not failed["retryable"] and "eve_input_poll" not in failed["nextTools"], failed
            assert call("eve_input_poll", {"id": failed["id"]}) == failed
            for i, (action, expected, verdict) in enumerate([
                (down, 2, "matched"), (down, 2, "alreadyMatched"), (up, 2, "notMatched"),
            ]):
                path = project / f"correlated-{i}.png"
                reply = call("eve_input_batch", {"actions": [action], "observation": "buttons",
                             "expect": {"held": expected}, "capture": True, "capturePath": str(path)})
                deadline = time.monotonic() + 8
                while reply["status"] == "pending" and time.monotonic() < deadline:
                    time.sleep(0.025)
                    reply = call("eve_input_poll", {"id": reply["id"]})
                assert reply["ok"] and reply["gameplayResponse"] == verdict, reply
                assert reply["frameId"] == reply["stateFrameId"] > 0, reply
                assert reply["before"]["held"] == (0 if i == 0 else 2), reply
                assert reply["after"]["held"] == (2 if action["down"] else 0), reply
                with Image.open(path) as png:
                    red, green, _ = png.convert("RGB").getpixel((png.width // 2, png.height // 2))
                    assert (red > green if action["down"] else green > red), (reply, red, green)
            try:
                result = send("rihgt", True)
            except McpError as error:
                assert "unknown mouse button" in str(error), error
            else:
                assert not result["ok"] and "unknown mouse button" in str(result), result

        # The examiner opens a fresh TCP connection for every request, including each poll.
        with runtime(exe, project, log, port, reconnect=True) as call:
            path = project / "short-connection.png"
            reply = call("eve_input_batch", {"actions": [down], "waitFrames": 4,
                         "observation": "buttons", "expect": {"held": 2},
                         "capture": True, "capturePath": str(path)})
            batch_id = reply["id"]
            deadline = time.monotonic() + 8
            while reply["status"] == "pending" and time.monotonic() < deadline:
                reply = call("eve_input_poll", {"id": batch_id})
            assert reply["ok"] and reply["captured"] and reply["injected"] == 1, reply
            assert reply["gameplayResponse"] == "matched" and reply["frameId"] == reply["stateFrameId"] > 0, reply
            assert call("eve_input_poll", {"id": batch_id}) == reply
            with Image.open(path) as png:
                red, green, _ = png.convert("RGB").getpixel((png.width // 2, png.height // 2))
                assert red > green, reply


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("eve", type=Path)
    parser.add_argument("--port", type=int, default=19243)
    args = parser.parse_args()
    check(args.eve.resolve(), args.port)
    print("Mouse names, legacy indices, inline waits, release timing and batch preflight passed.")
