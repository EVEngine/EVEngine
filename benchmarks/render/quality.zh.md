# 静态画质与 Cornell 校准实验

在 benchmarks/render 目录用 Python 3.11+ 环境执行。安装可选依赖后，原有 ClassicScenes 采集可以增加画质报告。

```sh
python3 -m pip install -r requirements-quality.txt
python3 run_classic.py "$GRAPHICS_TEST" --output "$PWD/base"
python3 run_classic.py "$GRAPHICS_TEST" --baseline "$PWD/base" --output "$PWD/current" --quality
python3 -m unittest test_quality test_run_classic
```

打开 current/index.html。保留整个目录，HTML 使用相对路径。results.json 保留采集记录，quality.json 增加逐图指标。采集完成与生成报告是两个步骤。比较限定同尺寸 8 位 sRGB，忽略透明度，无缩放或自动曝光匹配。SSIM 使用 RGB 三通道平均、11×11 高斯窗口、σ=1.5、总体协方差。NVIDIA FLIP 使用 LDR、67 像素/度、Magma 误差图。不能用这两项证明光照物理正确，也不能评价时域稳定性。

## 独立参考与 Godot 4.6

```sh
set -e
D="$PWD/cornell-run"
python3 cornell_reference.py "$D" --spp 512
godot --path adapters/godot --audio-driver Dummy --script capture.gd -- "$D/scene.json" "$D/godot.png" "$D/ids.png"
python3 check_visibility.py "$D/scene.json" "$D/ids.png" > "$D/visibility.json"
python3 quality_report.py "$D/albedo.png" "$D/godot.png" "$D/report" --label "Cornell v1 · Mitsuba / Godot 无光照"
```

无桌面的 Linux 可在 godot 前加 xvfb-run -a，必须启用真实渲染后端。输出目录使用新路径。保存控制台中的版本、设备及后端。可见性检查未通过时停止比较。

- Cornell v1 只读取仓库的三角形 OBJ/MTL 子集。共享 scene.json 以米为单位，Y 向上，镜头位于 (0,1,3.9)，朝 −Z，垂直视场 40°，384×384。与 ClassicScenes 原有飞行镜头、太阳光和 IBL 配置不同，禁止把原有五张截图直接与这里的参考图作等条件比较。
- Mitsuba 3 的 CPU 路径追踪采用双面 Lambert 漫反射，面板按原始 Ke 单面发光，无环境光，最大深度 12，盒式重建。每个种子使用指定 spp，最终取两批均值。reference.json 记录两批线性辐射值之间的 RMSE，误差仍需根据目标另做收敛验证。linear.exr 保存线性输出，path.png 仅作裁剪到 [0,1] 后转 sRGB 的预览。
- albedo.png 是 Mitsuba 首次命中的反照率 AOV。当前适配器只校准无光照底色与可见性。它们不模拟面板光照。边缘采样与输出量化也会产生差异。
- 物体编号从 1 起按 groups 顺序分配，背景为 0。使用独立 CPU 像素中心射线与三角形求交检查整个 ID 图。每通道允许 3 级量化误差，每组交并比至少 0.99，全图不匹配比例最多 0.1%。这是初始工程阈值，后续应在多设备校准。编号图能发现同底色物体消失。
- 复核报告时查看 report/index.html、report/quality.json 和 visibility.json。保留原始图及 scene.json。单独使用 quality_report.py 不会检查语义、协议或镜头，须先完成场景验收。

## 待验证的接入示例

两个适配器都只接收可信的本地生成器输出。当前未在相应编辑器中编译或运行，不能发布为已验证结果。

- Unity 在空白 Built-in 工程选择 Linear 色彩空间，安装 com.unity.nuget.newtonsoft-json，将 adapters/unity/CornellCapture.cs 放入 Assets/Editor。设置环境变量 CORNELL_SCENE 为 scene.json 绝对路径，启动 Unity 时使用 -batchmode -projectPath 工程路径 -executeMethod CornellCapture.Run -quit，保留图形设备。读取同目录 unity.png、unity_ids.png。
- UE5 启用 Procedural Mesh Component 插件，模块依赖 Engine、Json、ProceduralMeshComponent。将 adapters/ue5/CornellCapture.h 加入项目。创建双面 Unlit 材质，Vertex Color RGB 接 Emissive，启用程序网格所需的着色器变体。空白世界中禁用预曝光、雾和后处理，在游戏线程调用 CaptureCornell(World, Material, SceneJsonAbsolutePath)。先确认着色器编译完成。读取同目录 ue5.png、ue5_ids.png。顶点色为线性 8 位，存在量化误差。
- 分别替换示例中的底色图与编号图路径。禁止用路径追踪光照预览代替反照率参考。不同引擎使用独立报告目录。

## EVEngine 与 Godot 配对校准

仓库根目录已有配置完成的桌面构建时，使用以下流程。构建需要 Vulkan、Poco JSON、图形与图像模块，运行时需要 shaderc 或 PATH 中的 glslc。旧版 ClassicScenes 加载测试还需要 model3d。安装上述 Python 依赖。Linux 无显示器时在最后一行命令前加 xvfb-run -a。

```sh
cmake -S . -B "$BUILD" -DEVENGINE_BUILD_RENDER_BENCHMARK=ON -DEVENGINE_MODULE_model3d=ON
cmake --build "$BUILD" --target render_benchmark -j4
python3 benchmarks/render/cornell_reference.py "$PWD/reference" --spp 512
python3 benchmarks/render/run_cornell.py "$BUILD/benchmarks/render/render_benchmark" "$PWD/reference" "$PWD/paired" --godot "$(command -v godot)"
```

省略 --godot 可仅运行 EVEngine。多配置构建请指向相应配置的可执行文件。单独调试原生采集时运行 `render_benchmark cornell scene.json 新目录`。配对运行器核对输入场景与当前仓库生成器一致，记录二进制和图片 SHA-256、控制台日志、每组 IoU、错误像素数与底色差异。每端以同一份 Mitsuba 反照率为参考。编号验收失败时不给该端评分，报告状态为 incomplete，进程返回非零。只有全部通过才生成 index.html。

EVEngine 直接提交共享三角形及反向绕序副本，使用引擎相机、标准网格顶点着色器与深度测试。片元着色器只输出线性颜色，禁用色调映射、抗锯齿、阴影与环境效果，最终呈现执行 sRGB 编码。底色来自线性 Kd，编号按 sRGB 码值解码后再提交。每种输出渲染四帧再读回。该实验不覆盖模型导入、光照、默认 PBR、帧率或硬件吞吐，也不改变其他工作负载的默认画质。

## Q01–Q08 全套测试

使用上一节的构建和参考目录，在仓库根目录运行以下命令。纯 EVEngine 运行可去掉 --godot。启用时仅 Q01 有 Godot 同场景对照。其余七项均使用 EVEngine 原生可执行文件。新建空的输出路径，避免覆盖上一轮。

```sh
python3 benchmarks/render/run_cornell.py "$BUILD/benchmarks/render/render_benchmark" "$PWD/reference" "$PWD/quality-run" --quality-suite --godot "$(command -v godot)"
```

查看 quality-run/evengine/suite.html 和 quality-run/evengine/quality.json。根目录 index.html 对应 Q01。可执行文件单独调用方式为 `render_benchmark quality scene.json 新目录`。JSON 的 status 表示采集状态，各项检查在 response_checks。退出码 0 表示采集与检查通过，1 表示采集或可见性验证失败，2 表示完整采集后有检查未通过（命令行用法错误也返回 2，按报告区分）。重跑使用不同输出目录，比较两次 quality.json 中的图像哈希和指标。PNG 样本为 SDR，所有全图平均绝对差使用 0–255 码值，除非单独说明。原生渲染与读回在同一进程按固定顺序完成，不能用来测 FPS。

| 编号 | 场景与度量 | 初步判据和局限 |
|---|---|---|
| Q01 | 前述 384×384 Cornell 底色及编号校准 | 编号门槛通过后才发布其他评分 |
| Q02 | 专用 Lambert 片元着色器，三角形平面法线朝镜头，光向量 normalize(0.6,1,0.65)，出射值为 Kd × max(0,N·L)。CPU 独立求交计算同一公式 | 最大通道差超过 3 的像素少于 148 个。此项不评判默认 PBR |
| Q03 | 原生方向光，只有两个箱体投影。CPU 从可见地面向光源求交，独立预测遮挡，比较默认偏移、偏移 0.005、光源 X 取反及普通前向路径。每组使用对应无阴影帧 | 线性 RGB 均值大于 0.01 的地面变暗超过 10% 视为阴影。每组 IoU 大于 0.5。掩码红色为少投、青色为多投。软边缘、量化和滤波会影响结果 |
| Q04 | 原生直接光下 3×5 球阵列。金属度 0、0.5、1，粗糙度 0.1 至 0.9，步长 0.2。记录各球中心 41×41 线性亮度及相对全介质图的差 | 金属度变化须有响应。没有将粗糙度与亮度的关系假定为单调 |
| Q05 | 关闭直射与环境常数，用固定 6 面色块立方体贴图，强度 0、0.5、1 | 全图线性 RGB 均值严格递增。禁用光源的黑帧是有意的对照 |
| Q06 | 引擎 rtgi 屏幕空间单次反弹，high，半径 0.8、厚度 0.65、强度 1。每次开启后采 12 帧中的末帧。比较彩墙与同值灰墙下 GI 开关差的差，排除直接换色影响 | 非墙接收面至少一个像素变化超过 1 级，且地面左前局部红色增量为正。独立 CPU 漫反射算例用 8×16 面元积分左墙前部 0.5×1 的无遮挡区域，只用于验证信号方向。屏幕空间、BRDF、量化和历史帧均可能影响信号。没有信号不等于所有场景均无 GI |
| Q07 | 金属度固定为 1，仅由环境贴图照明。粗糙度分级与统一 0.9 对比，另移动相机观察视角变化 | 两个对照都须有响应。只覆盖间接镜面 IBL，未验证 SSR 或硬件光追 |
| Q08 | 同一路径运行关闭和开启 TAA 两轮，首帧各渲染 8 次，之后每帧渲染一次。0–3 静止，4–11 每帧横移 0.004，12 切至 −0.22，13–15 静止。验证历史纹理有效，报告帧间差与切镜新露出背景的残留 | 原始序列须移动，TAA 相对原图须有响应。残留区域取前帧最大通道大于 40、切镜后原始图纯黑的像素。亚像素覆盖也会贡献残差。未做运动补偿，不能用帧间差单独判定抗锯齿优劣 |

以上阈值用于发现明显异常，尚未经过多设备统计校准。运行环境、方向光强度、几何、着色器、图像处理或公式变更应单独记录，禁止用通过项数作画质总分。
