"""Publish Q01–Q08 observations. Completion is independent of feature response."""
import json
from pathlib import Path

from quality_metrics import analyze
from quality_report import measure
from run_classic import digest, load_png


def review(metrics):
    """Minimum response checks. These are not thresholds for perceptual quality."""
    q = metrics
    return {
        "Q01": q["Q01"]["visibility"]["passed"],
        "Q02": q["Q02"]["pixels_over_3"] < 148,
        "Q03": all(m["iou"] > .5 for m in q["Q03"].values()),
        "Q04": q["Q04"]["metallic_mae"] > 0,
        "Q05": q["Q05"]["off"] < q["Q05"]["half"] < q["Q05"]["on"],
        "Q06": q["Q06"]["receiver_pixels_over_1"] > 0 and q["Q06"]["patch_native_rgb"][0] > 0,
        "Q07": min(q["Q07"].values()) > 0,
        "Q08": q["Q08"]["pan_raw_delta"] > 0 and max(q["Q08"]["pan_vs_raw"]) > 0,
    }


def publish(scene, folder, q01):
    q = {"Q01": {key: q01[key] for key in ("visibility", "ssim_rgb", "flip_67ppd")}}
    q.update(analyze(scene, folder))
    q["Q02"].update(measure(load_png(folder / "lambert_cpu.png"),
                             load_png(folder / "q02_lambert.png"), folder / "lambert_flip.png"))
    checks = review(q)
    report = {"protocol": "evengine-quality-v1", "metrics": q, "response_checks": checks,
              "images_sha256": {p.name: digest(p) for p in sorted(folder.glob("*.png"))}}
    (folder / "quality.json").write_text(json.dumps(report, indent=2, allow_nan=False), encoding="utf-8")
    write_page(folder, q, checks)
    return checks


def write_page(folder, q, checks):
    sections = [
        ("几何与底色", f'CPU 编号差异 {q["Q01"]["visibility"]["mismatch_pixels"]} 像素 · '
         f'相对 Mitsuba 反照率 SSIM {q["Q01"]["ssim_rgb"]:.6f}',
         [("evengine", "无光照"), ("evengine_ids", "物体编号"), ("flip", "FLIP 误差")]),
        ("Lambert 直接光照", f'专用着色器与 CPU 参考的平均绝对差 {q["Q02"]["mae_8bit"]:.4f} / 255',
         [("lambert_cpu", "CPU 参考"), ("q02_lambert", "EVEngine"), ("lambert_flip", "FLIP 误差")]),
        ("动态阴影", "地面阴影 IoU　" + "　".join(f'{name} {q["Q03"][key]["iou"]:.3f}' for key, name in
         [("on", "默认"), ("bias", "偏移"), ("moved", "转向"), ("forward", "普通前向")])
         + "。掩码白色为重合，红色为漏投，青色为多投。",
         [("q03_off","关闭"), ("q03_on","默认偏移"), ("mask_on","默认掩码"),
          ("q03_bias","偏移 0.005"), ("q03_moved","光源转向"), ("mask_moved","转向掩码")]),
        ("PBR 材质", "行方向金属度 0 / 0.5 / 1，列方向粗糙度 0.1 至 0.9。数值为球心区域线性亮度。",
         [("q04_dielectric","全介质对照"), ("q04_chart","15 球材质阵列")]),
        ("环境光照", "全图线性 RGB 均值　" + " / ".join(f'{x:.5f}' for x in q["Q05"].values()),
         [("q05_off","无环境光"), ("q05_half","强度 0.5"), ("q05_on","强度 1")]),
        ("屏幕空间 GI 与颜色反弹", f'彩墙与灰墙开关差分后，{q["Q06"]["receiver_pixels_over_1"]} 个接收像素变化超过 1 级。'
         f'地面局部红通道变化 {q["Q06"]["patch_native_rgb"][0]:+.3f}，独立漫反射算例 '
         f'{q["Q06"]["patch_cpu_rgb"][0]:+.3f}。算例只验证信号方向，不能当作引擎误差。',
         [("q06_off","彩墙关闭 GI"), ("q06_on","彩墙开启 GI"), ("q06_gray_on","灰墙开启 GI")]),
        ("间接镜面反射", f'金属球粗糙度对照平均差 {q["Q07"]["roughness_mae"]:.3f} / 255。'
         "视角变化同时包含投影变化。",
         [("q07_reflection","分级粗糙度"), ("q07_rough","统一粗糙度 0.9"), ("q07_moved","移动视角")]),
        ("时域抗锯齿", f'静止段帧间平均差，关闭 {q["Q08"]["static_raw_delta"]:.3f}，'
         f'开启 {q["Q08"]["static_taa_delta"]:.3f}。拖动查看 16 帧，4–11 缓移，12 切镜。',
         [("q08_raw_0","关闭 TAA"), ("q08_taa_0","开启 TAA")]),
    ]
    page = ['''<!doctype html><html lang="zh"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>EVEngine · 渲染质量实验</title><style>
body{background:#10171e;color:#e8eff7;max-width:1120px;margin:auto;padding:4vw;font:16px/1.65 system-ui}
section{border-top:1px solid #385062;margin-top:2rem}article{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(280px,100%),1fr));gap:15px}
figure{margin:0}img,input{width:100%}a,small{color:#80ddc8}p,figcaption{color:#bfceda}b{color:#ffb868}
pre{overflow:auto}small,b{font-size:14px}input{accent-color:#80ddc8}</style>
<h1>EVEngine · 渲染质量实验</h1>
<p>384 × 384 · Vulkan · <a href="../index.html">Q01 参考图对比</a> · <a href="quality.json">完整指标</a></p>
<p>Q01、Q02 和 Q03 有独立几何或像素参考。其余检查测量参数响应，不作跨引擎排名。亮色热图表示较大的感知差异。</p>''']
    for i, (title, note, images) in enumerate(sections, 1):
        key = f"Q{i:02d}"
        badge = "<small>检查通过</small>" if checks[key] else "<b>需复核</b>"
        page.append(f'<section><h2>{key}　{title}　{badge}</h2><p>{note}</p>')
        if i == 8:
            page.append('<label>帧 <output id="idx">0</output><input type="range" min="0" max="15" value="0"></label>')
        page.append("<article>")
        for name, label in images:
            page.append(f'<figure><img id="{name}" alt="{label}" src="{name}.png"><figcaption>{label}</figcaption></figure>')
        page.append("</article>")
        if i == 4:
            page.append("<pre>" + "\n".join("   ".join(f"{v:.4f}" for v in row)
                                         for row in q[key]["linear_luminance"]) + "</pre>")
        page.append(f'<details><summary>测量数据</summary><pre>{json.dumps(q[key], indent=2)}</pre></details></section>')
    page.append('''<script>document.querySelector("input").oninput=function(){
    document.getElementById("idx").value=this.value;
    for(const mode of ["raw","taa"])document.getElementById("q08_"+mode+"_0").src="q08_"+mode+"_"+this.value+".png";
    };</script></html>''')
    (Path(folder) / "suite.html").write_text("\n".join(page), encoding="utf-8")
