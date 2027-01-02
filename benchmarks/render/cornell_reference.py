"""Render the repository Cornell fixture with Mitsuba, independently of EVEngine."""
import argparse
import json
from pathlib import Path
import tempfile

import mitsuba as mi
import numpy as np
from PIL import Image

from run_classic import ASSETS, asset_hashes

mi.set_variant("llvm_ad_rgb")


def fixture():
    base = ASSETS / "cornell/CornellBox-Original"
    materials = {}
    vertices = []
    for line in base.with_suffix(".mtl").read_text().splitlines():
        match line.split():
            case ["newmtl", name]:
                materials[name] = {"name": name, "indices": []}
            case [("Kd" | "Ke") as key, *rgb]:
                materials[name][key] = list(map(float, rgb[:3]))
    for line in base.with_suffix(".obj").read_text().splitlines():
        match line.split():
            case ["v", *xyz]:
                vertices.append(list(map(float, xyz)))
            case ["usemtl", name]:
                group = materials[name]
            case ["f", a, b, c]:
                group["indices"].extend(int(i) - 1 for i in (a, b, c))
    return dict(protocol="cornell-v1", size=384, fov=40, eye=[0, 1, 3.9],
                vertices=vertices, groups=list(materials.values()), assets=asset_hashes("cornell"))


def render(data, folder, spp):
    scene = dict(type="scene", integrator=dict(type="aov", aovs="color:albedo",
                 beauty=dict(type="path", max_depth=12)),
                 sensor=dict(type="perspective", fov=data["fov"], fov_axis="y",
                 to_world=mi.ScalarTransform4f.look_at(origin=data["eye"], target=[0, 1, 0], up=[0, 1, 0]),
                 film=dict(type="hdrfilm", width=data["size"], height=data["size"],
                           rfilter=dict(type="box"))))
    with tempfile.TemporaryDirectory() as tmp:
        for group in data["groups"]:
            obj = Path(tmp) / (group["name"] + ".obj")
            indices = np.array(group["indices"]).reshape(-1, 3) + 1
            obj.write_text("".join("v %s %s %s\n" % tuple(v) for v in data["vertices"])
                           + "".join("f %d %d %d\n" % tuple(f) for f in indices))
            shape = dict(type="obj", filename=str(obj), face_normals=True,
                         bsdf=dict(type="diffuse", reflectance=dict(type="rgb", value=group["Kd"])))
            if not any(group["Ke"]):
                shape["bsdf"] = dict(type="twosided", nested=shape["bsdf"])
            if any(group["Ke"]):
                shape["emitter"] = dict(type="area", radiance=dict(type="rgb", value=group["Ke"]))
            scene["shape_" + group["name"]] = shape
        model = mi.load_dict(scene)
        samples = []
        for seed in (17, 43):
            total = 0
            for i in range(0, spp, 16):
                count = min(16, spp - i)
                total += np.array(mi.render(model, seed=seed + i * 2, spp=count)) * count
            samples.append(total / spp)
    avg = (samples[0] + samples[1]) / 2
    if avg.shape[-1] != 6 or not np.isfinite(avg).all() or avg[:, :, :3].max() < 1:
        raise RuntimeError("invalid radiance or AOV")
    mi.Bitmap(avg[:, :, :3].copy()).write(str(folder / "linear.exr"))
    for name, rgb in (("path", avg[:, :, :3]), ("albedo", avg[:, :, 3:])):
        x = np.clip(rgb, 0, 1)
        srgb = np.where(x <= .0031308, 12.92 * x, 1.055 * x ** (1 / 2.4) - .055)
        Image.fromarray(np.rint(srgb * 255).astype("uint8")).save(folder / (name + ".png"))
    diff = (samples[0] - samples[1])[:, :, :3]
    return {"spp_per_seed": spp, "seeds": [17, 43], "mitsuba": mi.__version__,
            "linear_rmse_between_seeds": float(np.sqrt(np.mean(diff ** 2)))}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--spp", type=int, default=64)
    args = parser.parse_args()
    if args.spp < 1:
        parser.error("spp must be positive")
    args.output.mkdir(parents=True)
    data = fixture()
    (args.output / "scene.json").write_text(json.dumps(data, indent=2))
    summary = render(data, args.output, args.spp)
    (args.output / "reference.json").write_text(json.dumps(summary, indent=2))
    print(summary)
