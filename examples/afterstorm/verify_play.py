"""Play the complete adventure using legal actions and real engine frames.

Start `eve run --mcp-port=7539 examples/afterstorm`, then run this file.
No teleportation, inventory grants, or gameplay eval. Evidence is written locally.
"""

import argparse
import importlib.util
import json
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port", type=int, nargs="?", default=7539)
    parser.add_argument("--skip-mail", action="store_true", help="finish with zero optional letters")
    args = parser.parse_args()
    suffix = "-no-mail" if args.skip_mail else ""
    receipt_path = f"evidence/playthrough{suffix}.json"
    root = Path(__file__).resolve().parent
    spec = importlib.util.spec_from_file_location("shared_mcp", root.parent / "ai-game" / "agent_demo.py")
    helper = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(helper)
    client = helper.McpClient("127.0.0.1", args.port)
    client.call("initialize", {"protocolVersion": "2025-06-18",
                              "clientInfo": {"name": "afterstorm-verifier", "version": "1"}})
    client.send({"jsonrpc": "2.0", "method": "notifications/initialized"})
    receipts = []

    def play(**request):
        result = helper.play(client, **request)
        receipts.append({"request": request, "response": result})
        return result

    def state():
        return play(op="observe", observation="island-state")["state"]

    def act(action):
        return play(op="act", action=action)

    def step(frames=2):
        play(op="step", clock="frame", count=frames)
        helper.wait_until_paused(client)

    def wait_for(field, value):
        for _ in range(60):
            observed = state()
            if observed[field] == value:
                return
            step(30)
        raise AssertionError(f"Timed out waiting for {field}={value}: {state()}")

    def walk(x, y):
        for axis, target, positive, negative in [("x", x, "right", "left"), ("y", y, "down", "up")]:
            for _ in range(40):
                before = state()[axis]
                delta = target - before
                if abs(delta) <= 14:
                    break
                act(positive if delta > 0 else negative)
                step(max(2, min(60, round(abs(delta) / 3))))
                act("stop")
                if abs(state()[axis] - before) < 0.5:
                    raise AssertionError(f"Blocked walking to {(x, y)}: {state()}")
            assert abs(state()[axis] - target) <= 14, (axis, target, state())

    def approach_service_point():
        # This walk reaches the relocated service point from the south, outside
        # the original sprite-centered interaction radius even at walk tolerance.
        walk(695, 445)
        observed = state()
        assert observed["near"] == "generator", observed

    def capture(name):
        # A first capture may arm readback; a subsequent rendered frame supplies it.
        for attempt in range(4):
            step(2)
            try:
                result = play(op="capture", path=f"evidence/{name}{suffix}.png")
                if result.get("ok") is False:
                    raise RuntimeError(result["error"])
                return result
            except RuntimeError as exc:
                if "no presented frame" not in str(exc) or attempt == 3:
                    raise

    def pickup(x, y, item, count):
        walk(x, y)
        act("interact")
        assert state()[item] == count, state()

    session = None
    try:
        assert play(op="status")["contractId"] == "examples/afterstorm"
        started = json.loads(client.tool("eve_agent_session_start", {
            "objective": "Play Afterstorm from title to departure through legal actions",
            "criteria": [{"id": "campaign", "description": "Finish the repair and departure loop"},
                         {"id": "gates", "description": "Resource gates, collision, pause and retry work"},
                         {"id": "visual", "description": "Capture real frames before and after repair"}]}))
        assert started.get("status") == "applied", started
        session = started["sessionId"]
        for phase in ["modify", "run"]:
            client.tool("eve_agent_session_advance", {"sessionId": session, "phase": phase})
        play(op="clock", mode="pause")
        act("restart")
        capture("title")
        act("start")
        assert state()["phase"] == "explore", state()
        act("right")
        step(10)
        act("stop")
        step(2)
        assert state()["x"] > 320, state()
        act("pause")
        paused = state()
        act("right")
        step(15)
        assert state()["x"] == paused["x"] and state()["elapsed"] == paused["elapsed"]
        act("pause")
        act("stop")
        approach_service_point()
        act("interact")
        assert not state()["power"] and state()["phase"] == "explore"
        walk(830, 490)
        act("interact")
        assert not state()["bridge"]
        act("right")
        step(60)
        act("stop")
        assert state()["x"] < 895, state()
        walk(700, 490)
        walk(240, 555)
        act("interact")
        assert state()["copper"] == 1
        act("interact")
        assert state()["copper"] == 1  # no duplicate collection
        pickup(475, 755, "copper", 2)
        pickup(195, 735, "timber", 1)
        pickup(680, 645, "timber", 2)
        if args.skip_mail:
            walk(570, 275)
            assert state()["mail"] == 0
        else:
            pickup(570, 275, "mail", 1)
        walk(570, 380)  # approach the generator from its open service side
        approach_service_point()
        act("interact")
        assert state()["phase"] == "tuning"
        act("interact")
        assert state()["mistakes"] == 1 and state()["copper"] == 2
        act("cancel")
        assert state()["phase"] == "explore"
        act("interact")
        for action in ["up", "up", "right", "up", "right", "down"]:
            act(action)
        capture("generator")
        act("interact")
        assert state()["power"] and state()["copper"] == 0
        capture("power-restored")
        walk(830, 490)
        act("interact")
        wait_for("bridge", True)
        assert state()["bridge"] and state()["timber"] == 0
        walk(1040, 490)
        capture("bridge-open")
        walk(1240, 485)
        act("interact")
        assert state()["phase"] == "explore" and not state()["repaired"]
        if args.skip_mail:
            walk(1390, 560)
            assert state()["mail"] == 0
        else:
            pickup(1390, 560, "mail", 2)
        pickup(1280, 675, "battery", 1)
        walk(1200, 550)
        walk(1040, 490)
        walk(820, 490)
        walk(500, 390)
        walk(365, 390)
        act("interact")
        assert state()["repaired"] and state()["battery"] == 0
        capture("workshop-restored")
        walk(820, 490)
        walk(1040, 490)
        walk(1240, 485)
        act("interact")
        assert state()["phase"] == "launching"
        step(180)
        capture("departure")
        wait_for("phase", "complete")
        assert state()["phase"] == "complete" and state()["repairs"] == 3
        final = state()
        assert final["mail"] == (0 if args.skip_mail else 2), final
        capture("complete")
        act("restart")
        reset = state()
        assert reset["phase"] == "title" and reset["repairs"] == 0 and reset["mail"] == 0
        assert not reset["power"] and not reset["bridge"] and not reset["repaired"]
        for phase in ["observe", "verify"]:
            client.tool("eve_agent_session_advance", {"sessionId": session, "phase": phase})
        for criterion, kind, artifact in [("campaign", "runtime-observation", receipt_path),
                                           ("gates", "runtime-observation", receipt_path),
                                           ("visual", "screenshot", f"evidence/complete{suffix}.png")]:
            result = json.loads(client.tool("eve_agent_session_evidence", {
                "sessionId": session, "criterionId": criterion, "kind": kind,
                "status": "pass", "summary": f"Afterstorm {criterion} verified", "artifact": artifact}))
            assert result.get("status") == "applied", result
        completed = json.loads(client.tool("eve_agent_session_complete", {
            "sessionId": session, "summary": "Complete legal-action playthrough and recovery checks passed"}))
        assert completed.get("phase") == "complete", completed
        (root / receipt_path).write_text(json.dumps(
            {"final": final, "reset": reset, "session": completed, "receipts": receipts}, indent=2) + "\n",
            encoding="utf-8")
        print("PASS: legal movement, collision, resource gates, tuning recovery, full campaign, restart, captures")
        print(json.dumps(final))
    except Exception:
        if session is not None:
            client.tool("eve_agent_session_abort", {"sessionId": session, "reason": "Playthrough assertion failed; inspect and iterate"})
        raise
    finally:
        play(op="clock", mode="play")
        client.sock.close()


if __name__ == "__main__":
    main()
