"""CPU references and response measurements for the EVEngine Q02–Q08 captures."""
import numpy as np
from PIL import Image

from check_visibility import reference
from run_classic import load_png


def pixels(folder, stem):
    image = load_png(folder / f"{stem}.png")
    if image.size != (384, 384):
        raise ValueError(f"{stem}: wrong dimensions")
    return np.asarray(image, dtype=np.float64)


def linear(rgb):
    v = rgb / 255
    return np.where(v <= .04045, v / 12.92, ((v + .055) / 1.055) ** 2.4)


def encode(rgb):
    x = np.clip(rgb, 0, 1)
    return np.rint(np.where(x <= .0031308, 12.92*x, 1.055*x**(1/2.4)-.055)*255).astype(np.uint8)


def floor_shadow(scene, xyz, light):
    """Ray test the visible floor against the two box meshes, from the surface towards the sun."""
    blocked = np.zeros(len(xyz), dtype=bool)
    for group in scene["groups"]:
        if group["name"] not in ("shortBox", "tallBox"):
            continue
        vertices = np.asarray(scene["vertices"])
        for a, b, c in vertices[np.array(group["indices"], dtype=int).reshape(-1, 3)]:
            e, f = b-a, c-a
            h = np.cross(light, f)
            det = e @ h
            if abs(det) < 1e-10:
                continue
            q = np.cross(xyz-a, e)
            u, v, t = (xyz-a) @ h / det, q @ light / det, q @ f / det
            blocked |= (u >= 0) & (v >= 0) & (u+v <= 1) & (t > 1e-5)
    return blocked


def wall_control(scene, xyz, labels, normals):
    """Diffuse one-bounce control on the front-left floor strip, in linear units.

    The strip and sending patch are left of both boxes. Only the left wall
    contributes here. Integrate its unoccluded, directly lit front patch.
    """
    mask = ((labels == 3) & (xyz[..., 0] < -.75) & (xyz[..., 2] > .35))
    floor = xyz[mask]
    left = scene["groups"][0]
    vertices = np.array(scene["vertices"])
    ids = left["indices"]
    a, b, c = vertices[ids[:3]]
    # Use the bottom edge from back to front and the vertical edge at the front.
    bottom = vertices[np.unique(ids)]
    bottom = bottom[bottom[:, 1] == 0]
    back, front = bottom[bottom[:, 2].argsort()]
    tangent = (front - back) / np.linalg.norm(front - back)
    wall_n = np.cross(b-a, c-a)
    wall_n /= np.linalg.norm(wall_n)
    if wall_n[0] < 0:
        wall_n *= -1
    sun = np.array([.6, 1, .65])
    sun /= np.linalg.norm(sun)
    form = np.zeros(len(floor))
    for u in (np.arange(8) + .5) / 8:
        for v in (np.arange(16) + .5) / 16:
            delta = front - .5*u*tangent + [0, v, 0] - floor
            d2 = np.sum(delta**2, axis=1)
            form += np.maximum(0, (delta * normals[mask]).sum(axis=1)) * np.maximum(0, -delta @ wall_n) / d2**2
    form *= .5 / (8*16*np.pi)
    receiver = np.array(scene["groups"][2]["Kd"])
    factor = .65 * max(0, wall_n @ sun) / np.pi
    direct = .65 * np.maximum(0, normals[mask] @ sun)[:, None] * receiver / np.pi

    def illuminated(kd):
        return encode(direct + receiver * form[:, None] * factor * np.array(kd)).astype(float)

    return mask, illuminated(left["Kd"]) - illuminated([.3]*3)


def lighting(scene, folder):
    labels, normals, xyz = reference(scene, surfaces=True)
    kd = np.array([[0, 0, 0]] + [g["Kd"] for g in scene["groups"]])
    light = np.array([.6, 1., .65])
    light /= np.linalg.norm(light)
    expected = encode(kd[labels] * np.maximum(normals @ light, 0)[..., None])
    Image.fromarray(expected).save(folder / "lambert_cpu.png")
    delta = abs(pixels(folder, "q02_lambert") - expected)
    direct = {"mae_8bit": float(delta.mean()), "pixels_over_3": int((delta.max(axis=2) > 3).sum())}
    floor = labels == 3
    shadows = {}
    for case, off, direction in (("on", "off", light), ("bias", "off", light), ("forward", "forward_off", light),
                                 ("moved", "moved_off", light * [-1, 1, 1])):
        truth = floor_shadow(scene, xyz[floor], direction)
        base = linear(pixels(folder, "q03_" + off))[floor].mean(axis=1)
        lit = linear(pixels(folder, "q03_" + case))[floor].mean(axis=1)
        measured = (base > .01) & (lit < base * .9)
        mask = np.zeros(expected.shape, dtype=np.uint8)
        mask[floor] = np.stack((truth, measured, measured), axis=1).astype(np.uint8)*255
        Image.fromarray(mask).save(folder / f"mask_{case}.png")
        shadows[case] = {"expected_pixels": int(truth.sum()), "observed_pixels": int(measured.sum()),
                         "missed": int((truth & ~measured).sum()), "extra": int((measured & ~truth).sum()),
                         "iou": float((truth & measured).sum() / max(1, (truth | measured).sum()))}
    return direct, shadows, labels, wall_control(scene, xyz, labels, normals)


def grid(rgb):
    """Central 41x41 pixels of each sphere, in linear luminance."""
    luma = linear(rgb) @ [0.2126, 0.7152, 0.0722]
    scale = 192 / (4 * np.tan(np.deg2rad(20)))
    return [[float(luma[y-20:y+21, x-20:x+21].mean())
             for x in np.rint(192+np.arange(-2, 3)*.55*scale).astype(int)]
            for y in np.rint(192+np.arange(-1, 2)*.62*scale).astype(int)]


def temporal(folder):
    raw, taa = (np.stack([pixels(folder, f"q08_{mode}_{i}") for i in range(16)]).astype(np.float32)
                for mode in ("raw", "taa"))
    # Camera translates parallel to the sphere chart, then jumps at frame 12.
    # No world-space reprojection: compare corresponding frames and stationary segments.
    def mae(d):
        return float(np.abs(d).mean())

    trail = (raw[11].max(axis=2) > 40) & (raw[12].max(axis=2) == 0)
    if not trail.any():
        raise ValueError("camera cut exposed no background")
    return {"cut_exposed_pixels": int(trail.sum()),
            "cut_background_residual": [float(d[trail].mean()) for d in taa[12:]],
            "static_raw_delta": mae(np.diff(raw[:4], axis=0)),
            "static_taa_delta": mae(np.diff(taa[:4], axis=0)),
            "pan_vs_raw": [mae(d) for d in (taa-raw)[4:12]],
            "cut_vs_raw": [mae(d) for d in (taa-raw)[12:]],
            "post_cut_delta": [mae(d) for d in np.diff(taa[12:], axis=0)],
            "pan_raw_delta": mae(np.diff(raw[4:12], axis=0)),
            "pan_taa_delta": mae(np.diff(taa[4:12], axis=0))}


def analyze(scene, folder):
    direct, shadows, labels, (patch, control) = lighting(scene, folder)
    def read(name):
        return pixels(folder, name)

    def delta(a, b):
        return float(abs(read(a)-read(b)).mean())

    # Difference-in-differences removes direct changes from the wall recoloring.
    bounce = (read("q06_on")-read("q06_off")) - (read("q06_gray_on")-read("q06_gray_off"))
    receivers = np.isin(labels, [3, 4, 5, 6, 7])
    x = np.indices(labels.shape)[1]
    gi = {"patch_pixels": int(patch.sum()), "patch_cpu_rgb": control.mean(axis=0).tolist(),
          "patch_native_rgb": bounce[patch].mean(axis=0).tolist(),
          "on_off_mae": delta("q06_on", "q06_off"),
          "receiver_pixels_over_1": int((abs(bounce[receivers]).max(axis=1) > 1).sum())}
    for name, side in (("left", x < 192), ("right", x >= 192)):
        gi[name + "_rgb_delta"] = bounce[receivers & side].mean(axis=0).tolist()
    return {"Q02": direct, "Q03": shadows,
            "Q04": {"linear_luminance": grid(read("q04_chart")),
                    "metallic_mae": delta("q04_chart", "q04_dielectric")},
            "Q05": {s: float(linear(read("q05_"+s)).mean()) for s in ("off", "half", "on")},
            "Q06": gi,
            "Q07": {"roughness_mae": delta("q07_reflection", "q07_rough"),
                    "view_change_mae": delta("q07_reflection", "q07_moved")},
            "Q08": temporal(folder)}
