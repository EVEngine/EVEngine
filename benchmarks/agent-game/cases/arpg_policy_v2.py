"""Frozen common policy: normal player inputs only; consumes canonical read-only state."""

import math
import json
from pathlib import Path


def distance(a, b):
    return math.hypot(a[0] - b[0], a[2] - b[2])


def move_toward(pos, goal, yaw, away=False):
    dx, dz = goal[0] - pos[0], goal[2] - pos[2]
    if away:
        dx, dz = -dx, -dz
    if math.hypot(dx, dz) < 0.35:
        return []
    a = math.radians(yaw)
    forward = dx * math.sin(a) + dz * math.cos(a)
    right = dx * math.cos(a) - dz * math.sin(a)
    keys = []
    if abs(forward) > 0.35:
        keys.append("w" if forward > 0 else "s")
    if abs(right) > 0.35:
        keys.append("d" if right > 0 else "a")
    return keys


def intersects(start, end, bounds):
    """Segment against the closed XZ rectangle at the prescribed LOS height."""
    lo, hi = 0.0, 1.0
    for axis, (minimum, maximum) in zip((0, 2), bounds):
        origin = start[axis]
        delta = end[axis] - origin
        if delta == 0:
            if origin < minimum or origin > maximum:
                return False
        else:
            a, b = sorted(((minimum - origin) / delta, (maximum - origin) / delta))
            lo = max(lo, a)
            hi = min(hi, b)
            if lo > hi:
                return False
    return True


class CombatPolicy:
    def __init__(self, spec):
        self.world = spec["world"]
        self.last_attempt = None
        self.last_tick = None
        self.attempt = None

    def visible(self, pos, enemy, yaw, world):
        end = enemy["position"]
        dx, dz = end[0] - pos[0], end[2] - pos[2]
        dist = math.hypot(dx, dz)
        angle = math.radians(yaw)
        if dist > 14 or dx * math.sin(angle) + dz * math.cos(angle) < dist * 0.5 - 1e-9:
            return False
        for obstacle in self.world["obstacles"]:
            c, size = obstacle["center"], obstacle["size"]
            if abs(1 - c[1]) <= size[1] / 2 and intersects(
                pos, end, [(c[i] - size[i] / 2, c[i] + size[i] / 2) for i in (0, 2)]
            ):
                return False
        floor = self.world["floor"]
        for g in self.world["gates"]:
            z = g["z"]
            half = self.world["wall_thickness"] / 2
            left, right = g["opening_x"]
            spans = (
                [(floor["x_min"], left), (right, floor["x_max"])]
                if world[g["id"] + "_gate_open"]
                else [(floor["x_min"], floor["x_max"])]
            )
            if any(intersects(pos, end, [span, (z - half, z + half)]) for span in spans):
                return False
        return True

    def decide(self, s):
        tick = s["tick"]
        if self.attempt != s["attempt"] or self.last_tick is not None and tick < self.last_tick:
            self.last_attempt = None
        self.attempt = s["attempt"]
        self.last_tick = tick
        return self.combat_step(s)

    def combat_step(self, s):
        """Returns held keys and at most one edge command; 10Hz observation, no cheats."""
        state = s["state"]
        p = s["player"]
        pos = p["position"]
        cam = s["camera"]
        enemies = [e for e in s["enemies"] if e["hp"] > 0 and e.get("active", True)]
        if state == "title":
            return [], "Return", "start"
        if state in ("victory", "defeat"):
            return [], None, "terminal"
        if state == "paused":
            return [], "Escape", "resume"
        if not s["world"]["shrine_active"]:
            goal = [-3, 0, 3]
            return (
                ([], "g", "shrine")
                if distance(pos, goal) <= 1.8
                else (move_toward(pos, goal, cam["yaw"]), None, "approach_shrine")
            )
        if not enemies:
            goal = (
                [0, 0, 41]
                if s["world"]["boss_dead"]
                else ([0, 0, 32] if s["world"]["boss_gate_open"] else [0, 0, 14])
            )
            if s["world"]["boss_dead"] and distance(pos, goal) <= 1.8:
                return [], "g", "exit"
            return move_toward(pos, goal, cam["yaw"]), None, "progress"
        target = min(enemies, key=lambda e: (distance(pos, e["position"]), e["id"]))
        dist = distance(pos, target["position"])
        if p["action"] not in ("idle", "locomotion", "none"):
            return [], None, "wait_action"
        if p["hp"] <= 60 and p["heal_charges"] > 0:
            return [], "c", "heal"
        imminent = [
            e
            for e in enemies
            if e["action_phase"] == "windup"
            and e["phase_remaining"] <= 0.28
            and distance(pos, e["position"]) < 10
        ]
        if imminent and p["stamina"] >= 20 and p["dodge_cooldown"] <= 0:
            return ["d"], "space", "evade"
        for key in ["F", "E", "Q"]:
            sk = s["skills"][key]
            cost = {"F": 60, "E": 35, "Q": 25}[key]
            reach = {"F": 5, "E": 3.5, "Q": 6}[key]
            if sk["unlocked"] and sk["cooldown"] <= 0 and p["mana"] >= cost and dist <= reach:
                return [], key.lower(), "skill_" + key
        if cam["lock_id"]:
            self.last_attempt = None
        else:
            eligible = sorted(
                (e for e in enemies if self.visible(pos, e, cam["yaw"], s["world"])),
                key=lambda e: (distance(pos, e["position"]), e["id"]),
            )
            if eligible:
                best = eligible[0]
                # A rejected acquisition must yield to ordinary input. Rearm only
                # after the chosen target changes or the player has repositioned.
                if (
                    self.last_attempt is None
                    or best["id"] != self.last_attempt[0]
                    or distance(pos, self.last_attempt[1]) >= 1.0
                ):
                    self.last_attempt = (best["id"], tuple(pos))
                    return [], "Tab", "lock"
        if dist <= 2.35:
            return [], "mouse1", "basic"
        # Deterministic world-grid route is a harness concern. No engine-specific tactics.
        return move_toward(pos, target["position"], cam["yaw"]), None, "close_distance"


def default_policy():
    spec = Path(__file__).with_name("ARPG-01.spec.json")
    return CombatPolicy(json.loads(spec.read_text(encoding="utf-8")))
