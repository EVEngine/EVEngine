"""Query or move Afterstorm's authored service point in map pixels."""

import argparse
import json
import os
import sys
from pathlib import Path
from tempfile import NamedTemporaryFile


def unique_fields(pairs):
    result = dict(pairs)
    if len(result) != len(pairs):
        raise ValueError("duplicate JSON field")
    return result


def valid_position(point, area):
    if not isinstance(point, dict) or set(point) != {"x", "y"}:
        raise ValueError("expected point fields x and y")
    if any(type(value) not in (int, float) for value in point.values()):
        raise ValueError("point must contain numeric coordinates")
    if not (
        area["left"] <= point["x"] <= area["right"] and area["top"] <= point["y"] <= area["bottom"]
    ):
        raise ValueError("point is outside the authored service area")


def update(path, object_id, position):
    scene = json.loads(path.read_text(encoding="utf-8"), object_pairs_hook=unique_fields)
    if (
        not isinstance(scene, dict)
        or set(scene) != {"schema", "version", "id", "serviceArea", "point"}
        or scene["schema"] != "afterstorm.service-point"
        or type(scene["version"]) is not int
        or scene["version"] != 1
        or scene["id"] != "generator"
    ):
        raise ValueError("expected Afterstorm generator service-point document v1")
    if object_id != scene["id"]:
        raise ValueError(f"unknown service point ID: {object_id}")
    area = scene["serviceArea"]
    if (
        not isinstance(area, dict)
        or set(area) != {"left", "right", "top", "bottom"}
        or any(type(v) not in (int, float) for v in area.values())
        or not (
            0 <= area["left"] <= area["right"] <= 1536
            and 0 <= area["top"] <= area["bottom"] <= 1024
        )
    ):
        raise ValueError("invalid service area in island map coordinates")
    valid_position(scene["point"], area)
    if position is not None:
        candidate = {"x": position[0], "y": position[1]}
        valid_position(candidate, area)
        scene["point"] = candidate
        temp_path = None
        try:
            with NamedTemporaryFile(
                mode="w", encoding="utf-8", dir=path.parent, delete=False
            ) as temp:
                temp_path = Path(temp.name)
                json.dump(scene, temp, indent=4, allow_nan=False)
                temp.write("\n")
            temp_path.chmod(path.stat().st_mode)
            os.replace(temp_path, path)
        finally:
            if temp_path:
                temp_path.unlink(missing_ok=True)
    return scene


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("id", help="stable scene object ID")
    parser.add_argument("--set", dest="position", nargs=2, metavar=("X", "Y"), type=float)
    args = parser.parse_args()
    try:
        result = update(Path(__file__).with_name("service-point.json"), args.id, args.position)
    except (OSError, ValueError) as exc:
        print(json.dumps({"ok": False, "error": str(exc)}), file=sys.stderr)
        return 1
    print(json.dumps({"ok": True, "value": result}))
    return 0


if __name__ == "__main__":
    sys.exit(main())
