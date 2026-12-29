import copy
import importlib.util
import json
import math
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2] / "benchmarks/agent-game"


def load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


terrain = load("world_terrain", ROOT / "world_terrain.py")
combat = load("policy", ROOT / "cases/arpg_policy_v2.py")


class WorldRevision(unittest.TestCase):
    def test_land_mesh_and_feet_are_checked_independently(self):
        triangles = [
            [[x, terrain.height(x, z), z] for x, z in t]
            for a, b in terrain.land_cells()
            for t in terrain.triangles(a, b)
        ]
        feet = []
        for x, z in terrain.FOOT_PROBES:
            a = 2 * math.floor(x / 2)
            b = 2 * math.floor(z / 2)
            u, v = (x - a) / 2, (z - b) / 2
            # Independent plane interpolation from the shared diagonal.
            y = terrain.height(a, b) * (1 - max(u, v)) + terrain.height(a + 2, b + 2) * min(u, v)
            y += abs(u - v) * (terrain.height(a + 2, b) if u >= v else terrain.height(a, b + 2))
            feet.append([x, y, z])
        observation = dict(
            schema="world02.terrain-observation",
            version=1,
            land_triangles=triangles,
            standing_feet=feet,
        )
        self.assertEqual(terrain.evaluate(observation)["status"], "pass")
        feet[0][1] += 0.081
        triangles.pop()
        triangles[0][0][1] += 0.001
        errors = terrain.evaluate(observation)["errors"]
        self.assertEqual(errors["missing_triangles"], 1)
        self.assertEqual(errors["foot_surface_mismatch"], 1)
        self.assertEqual(errors["incorrect_vertex_height"], 1)

    def test_corridor_and_transition_are_continuous(self):
        for z in (-22, 0, 31, 52):
            for sign in (-1, 1):
                self.assertEqual(terrain.height(sign * 8, z), 2)
                self.assertAlmostEqual(terrain.height(sign * (8 + 1e-6), z), 2, places=10)
                x = sign * 12
                self.assertAlmostEqual(
                    terrain.height(x, z),
                    2
                    + 1.5 * math.sin(x * 0.08) * math.cos(z * 0.07)
                    + 0.4 * math.sin((x + z) * 0.19),
                )


class CombatRevision(unittest.TestCase):
    def setUp(self):
        self.p = combat.default_policy()
        self.s = dict(
            state="playing",
            tick=0,
            attempt=1,
            camera=dict(yaw=0, lock_id=None),
            player=dict(position=[0, 0, 10], action="idle", hp=100, heal_charges=2),
            enemies=[dict(id="A", hp=20, active=True, position=[0, 0, 18], action_phase="idle")],
            world=dict(shrine_active=True, entry_gate_open=True, boss_gate_open=False),
            skills={key: {"unlocked": False} for key in "FEQ"},
        )

    def test_failed_lock_yields_to_input_and_healing(self):
        snapshot = copy.deepcopy(self.s)
        self.assertEqual(self.p.decide(self.s)[1], "Tab")
        self.assertEqual(self.p.decide(self.s)[2], "close_distance")
        self.assertEqual(self.s, snapshot)
        self.s["player"]["hp"] = 45
        self.assertEqual(self.p.decide(self.s)[1], "c")
        self.s["player"]["hp"] = 100
        self.s["attempt"] += 1
        self.assertEqual(self.p.decide(self.s)[1], "Tab")

    def test_pillar_closed_gate_and_out_of_view_block_acquisition(self):
        world = self.s["world"]
        for pos, end in [
            ([5, 0, 15], [5, 0, 21]),
            ([0, 0, 24], [0, 0, 30]),
            ([0, 0, 10], [0, 0, 9]),
        ]:
            self.assertFalse(self.p.visible(pos, {"position": end}, 0, world))
        world["boss_gate_open"] = True
        self.assertTrue(self.p.visible([0, 0, 24], {"position": [0, 0, 30]}, 0, world))

    def test_retained_native_observations_use_one_policy_for_both_engines(self):
        for engine in ("godot", "evengine"):
            p = combat.default_policy()
            path = (
                ROOT
                / "results/2026-12-21-arpg"
                / engine
                / "independent-combat/observation/trace.jsonl"
            )
            states = [
                r["state"]
                for line in path.read_text(encoding="utf-8").splitlines()
                if isinstance((r := json.loads(line)).get("state"), dict)
            ]
            decisions = [p.decide(s)[2] for s in states]
            self.assertIn("heal", decisions)
            self.assertIn("close_distance", decisions)
            self.assertLess(decisions.count("lock"), len(states) // 10)
