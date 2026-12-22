"""Compare flat object IDs against independent pixel-center ray/triangle intersections."""
import argparse
import json
from pathlib import Path

import numpy as np
from PIL import Image


def reference(scene, *, surfaces=False):
    size = scene["size"]
    axis = ((np.arange(size) + .5) * 2 / size - 1) * np.tan(np.radians(scene["fov"] / 2))
    x, y = np.meshgrid(axis, -axis)
    rays = np.stack((x, y, -np.ones_like(x)), axis=-1)
    if surfaces:
        normals = np.zeros_like(rays)
    depth = np.full(x.shape, np.inf)
    labels = np.zeros(x.shape, dtype=np.uint8)
    vertices = np.asarray(scene["vertices"])
    for label, group in enumerate(scene["groups"], 1):
        for a, b, c in vertices[np.array(group["indices"]).reshape(-1, 3)]:
            e, f = b - a, c - a
            h = np.cross(rays, f)
            offset = scene["eye"] - a
            q = np.cross(offset, e)
            with np.errstate(divide="ignore", invalid="ignore"):
                det = h @ e
                u, v, t = (h @ offset) / det, (rays @ q) / det, (q @ f) / det
                hit = (u >= 0) & (v >= 0) & (u + v <= 1) & (t > 0) & (t < depth)
            labels[hit], depth[hit] = label, t[hit]
            if surfaces:
                normal = np.cross(e, f)
                if normal @ offset < 0:
                    normal = -normal
                normals[hit] = normal / np.linalg.norm(normal)
    if surfaces:
        return labels, normals, scene["eye"] + rays * np.where(labels, depth, 0)[..., None]
    return labels


def check(scene, image):
    expected = reference(scene)
    rgb = np.asarray(image.convert("RGB"), dtype=float)
    if rgb.shape[:2] != expected.shape:
        raise ValueError("unexpected image size")
    # Encode IDs as the low four bits, using exact sRGB code values 0, 127, 255.
    palette = np.array([[(i & 1) * 255, ((i >> 1) & 1) * 255, (i >> 2) * 127]
                        for i in range(len(scene["groups"]) + 1)])
    distance = np.max(abs(rgb[:, :, None] - palette), axis=-1)
    actual = np.where(distance.min(axis=-1) <= 3, distance.argmin(axis=-1), -1)
    scores = {}
    for label, group in enumerate(scene["groups"], 1):
        a, b = expected == label, actual == label
        scores[group["name"]] = float((a & b).sum() / max(1, (a | b).sum()))
    return {"iou": scores, "mismatch_pixels": int((expected != actual).sum()),
            "passed": min(scores.values()) >= .99 and float((expected != actual).mean()) <= .001}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("scene", type=Path)
    parser.add_argument("capture", type=Path)
    args = parser.parse_args()
    result = check(json.loads(args.scene.read_text()), Image.open(args.capture))
    print(json.dumps(result, indent=2))
    raise SystemExit(0 if result["passed"] else 1)
