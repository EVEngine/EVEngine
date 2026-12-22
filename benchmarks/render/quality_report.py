"""LDR comparisons in sRGB. No resampling, exposure matching or auto-alignment."""
import argparse
from html import escape
import json
import math
from pathlib import Path
from shutil import copyfile

import flip_evaluator
import numpy as np
from PIL import Image
from skimage.metrics import structural_similarity

from run_classic import digest, load_png


def measure(reference, candidate, heatmap):
    if reference.size != candidate.size or min(reference.size) < 11:
        raise ValueError("expected matching dimensions of at least 11x11")
    a, b = (np.asarray(im, dtype=np.float32) / 255 for im in (reference, candidate))
    score = structural_similarity(a, b, channel_axis=2, data_range=1.0,
                                  gaussian_weights=True, sigma=1.5, use_sample_covariance=False)
    magma, mean, _ = flip_evaluator.evaluate(a, b, "LDR", inputsRGB=True,
                                             parameters={"ppd": 67.0})
    metrics = {"ssim_rgb": float(score), "flip_67ppd": float(mean)}
    if not all(map(math.isfinite, metrics.values())) or not np.isfinite(magma).all():
        raise ValueError("non-finite quality measurement")
    Image.fromarray(np.rint(np.clip(magma, 0, 1) * 255).astype("uint8")).save(heatmap)
    return metrics


def write_html(folder, rows, title):
    page = ['''<!doctype html><html lang="zh"><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>渲染图像对比</title><style>
body{background:#111820;color:#edf2fa;font:16px/1.6 system-ui;margin:4vw}
section{display:grid;grid-template-columns:repeat(3,1fr);gap:1vw}
img{width:100%;display:block}p,figcaption{color:#b7cad7}figure{margin:0}
h2{border-top:1px solid #435161;padding-top:1em}a{color:inherit}
@media(max-width:680px){section{grid-template-columns:1fr}}</style><body>''',
            f'<h1>{escape(title)}</h1>',
            '<p>8 位 sRGB · 同尺寸逐像素对齐 · SSIM 越高越接近，FLIP 越低越接近。'
            '热图亮色表示感知差异较大。点击图片查看原图。相似度不代表画质排名。</p>']
    for label, ref, test, heat, metrics in rows:
        page.append(f'<h2>{escape(label)}</h2><p>SSIM {metrics["ssim_rgb"]:.6f}　'
                    f'FLIP (67 PPD) {metrics["flip_67ppd"]:.6f}</p><section>')
        for caption, path in zip(("参考", "待测", "FLIP 误差"), (ref, test, heat)):
            src = escape(path.relative_to(folder).as_posix())
            page.append(f'<figure><a href="{src}"><img loading="lazy" src="{src}" '
                        f'alt="{caption}"></a><figcaption>{caption}</figcaption></figure>')
        page.append('</section>')
    (folder / "index.html").write_text("\n".join(page) + "</body></html>", encoding="utf-8")


def classic_report(folder, baseline):
    manifest = folder / "results.json"
    report = json.loads(manifest.read_text(encoding="utf-8"))
    if report["status"] != "complete" or digest(baseline / "results.json") != report["baseline_sha256"]:
        raise ValueError("incomplete comparison or mismatched baseline")
    original = json.loads((baseline / "results.json").read_text(encoding="utf-8"))
    rows = []
    for scene, result in report["scenes"].items():
        for phase, frame in result["frames"].items():
            name = frame["image"]
            ref = folder / scene / ("ref_" + name)
            test = folder / scene / name
            heat = folder / scene / ("flip_" + name)
            copyfile(baseline / scene / name, ref)
            if (digest(ref) != original["scenes"][scene]["frames"][phase]["sha256"]
                    or digest(test) != frame["sha256"]):
                raise ValueError("image changed since capture")
            frame.update(measure(load_png(ref), load_png(test), heat))
            rows.append((f"{scene} / {phase}", ref, test, heat, frame))
    write_html(folder, rows, "EVEngine · 历史版本对比")
    (folder / "quality.json").write_text(json.dumps(report, indent=2), encoding="utf-8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--label", required=True)
    args = parser.parse_args()
    args.output.mkdir(parents=True)
    ref, test, heat = (args.output / name for name in ("reference.png", "candidate.png", "flip.png"))
    copyfile(args.reference, ref)
    copyfile(args.candidate, test)
    result = measure(load_png(ref), load_png(test), heat)
    result.update(label=args.label, reference_sha256=digest(ref), candidate_sha256=digest(test))
    write_html(args.output, [(args.label, ref, test, heat, result)], "渲染对照实验")
    (args.output / "quality.json").write_text(json.dumps(result, indent=2))
    print(result)
