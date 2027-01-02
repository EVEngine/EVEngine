"""Independent WORLD-02 land triangle and standing-foot checks in world metres."""

import argparse
import collections
import json
import math
from pathlib import Path

SPEC = json.loads((Path(__file__).parent / "cases/WORLD-02.spec.json").read_text(encoding="utf-8"))
STEP = SPEC["map"]["terrain_grid_step"]
MIN_X, MAX_X, MIN_Z, MAX_Z = SPEC["map"]["bounds"]
# Both sides of the corridor edge, both sides of cell diagonals, and different slopes.
FOOT_PROBES = [
    (sign * x, z)
    for sign in (-1, 1)
    for x in (7.5, 8.5, 9.5, 10.5, 12.5, 24.5)
    for z in (-19.25, 17.25, 37.75, 53.5)
]


def height(x, z):
    u = min(1.0, max(0.0, (abs(x) - 8) / 4))
    return 2 + u * u * (3 - 2 * u) * (
        1.5 * math.sin(x * 0.08) * math.cos(z * 0.07) + 0.4 * math.sin((x + z) * 0.19)
    )


def land_cells():
    for z in range(MIN_Z, MAX_Z, STEP):
        if any(lo < z + STEP / 2 < hi for lo, hi in SPEC["map"]["rivers"]):
            continue
        for x in range(MIN_X, MAX_X, STEP):
            yield x, z


def triangles(x, z):
    a = (x, z)
    b = (x + STEP, z)
    c = (x + STEP, z + STEP)
    d = (x, z + STEP)
    return (a, b, c), (a, c, d)


def point(value):
    if (
        not isinstance(value, list)
        or len(value) != 3
        or any(type(v) not in (int, float) or not math.isfinite(v) for v in value)
    ):
        raise ValueError("expected finite world-space XYZ")
    return value


def evaluate(observed):
    if (
        observed.get("schema") != "world02.terrain-observation"
        or type(observed.get("version")) is not int
        or observed["version"] != 1
    ):
        raise ValueError("unsupported terrain observation")
    expected = {tuple(sorted(t)) for x, z in land_cells() for t in triangles(x, z)}
    mesh = {}
    errors = collections.Counter()
    for tri in observed["land_triangles"]:
        if len(tri) != 3:
            raise ValueError("triangle must have three vertices")
        vertices = {}
        for v in tri:
            x, y, z = point(v)
            key = (round(x / STEP) * STEP, round(z / STEP) * STEP)
            if (
                abs(x - key[0]) > SPEC["tolerances"]["coordinates"]
                or abs(z - key[1]) > SPEC["tolerances"]["coordinates"]
            ):
                errors["off_grid_vertices"] += 1
            if abs(y - height(*key)) > SPEC["tolerances"]["analytic_height"]:
                errors["incorrect_vertex_height"] += 1
            vertices[key] = y
        key = tuple(sorted(vertices))
        if key in mesh:
            errors["duplicate_triangles"] += 1
        mesh[key] = vertices
    errors["missing_triangles"] = len(expected - mesh.keys())
    errors["unexpected_triangles"] = len(mesh.keys() - expected)
    probes = set(FOOT_PROBES)
    for foot in observed["standing_feet"]:
        x, y, z = point(foot)
        matches = [
            p
            for p in probes
            if max(abs(p[0] - x), abs(p[1] - z)) <= SPEC["tolerances"]["coordinates"]
        ]
        if len(matches) != 1:
            errors["unexpected_feet"] += 1
            continue
        probes.remove(matches[0])
        cx = math.floor(x / STEP) * STEP
        cz = math.floor(z / STEP) * STEP
        u, v = (x - cx) / STEP, (z - cz) / STEP
        first = u >= v
        t = triangles(cx, cz)[0 if first else 1]
        weights = (1 - u, u - v, v) if first else (1 - v, u, v - u)
        actual = mesh.get(tuple(sorted(t)))
        if actual is None or abs(y - sum(w * actual[k] for k, w in zip(t, weights))) > 0.08:
            errors["foot_surface_mismatch"] += 1
    errors["missing_feet"] = len(probes)
    return dict(
        case="WORLD-02",
        status="fail" if any(errors.values()) else "pass",
        expected_triangles=len(expected),
        expected_feet=len(FOOT_PROBES),
        errors=dict(errors),
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("observation", type=Path)
    args = parser.parse_args()
    try:
        result = evaluate(json.loads(args.observation.read_text(encoding="utf-8")))
    except (ValueError, OSError, KeyError, TypeError) as error:
        parser.exit(2, f"invalid observation: {error}\n")
    print(json.dumps(result, indent=2))
    raise SystemExit(result["status"] != "pass")
