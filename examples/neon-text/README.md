# 字体渲染的闪烁霓虹文字

使用随示例附带的 DejaVu Sans Bold TrueType 字体渲染正文与副标题。字形由 FreeType 栅格化到 GPU 图集，使用 `gfx.setFont()` + `gfx.print()` 绘制，自定义片元 Shader 提供青粉渐变、横向流光和轻微电流闪烁；柔光通过多层低透明度、不同偏移的同一字符串叠加产生。

在仓库根目录运行：

```sh
make run/macosx-debug GAME=examples/neon-text
# Linux: make run/linux-debug GAME=examples/neon-text
# Windows: make run/win32-debug GAME=examples/neon-text
```

## 修改文字和字体

编辑 `config.nut` 后重启示例：

```squirrel
neonText = "NEON"
neonCaption = "AFTER DARK"
fontPath = "assets/fonts/DejaVuSans-Bold.ttf"
```

正文根据字体度量自动居中，超过灯牌宽度时等比缩小。图集包含配置字符串所需的字形；若改为运行时动态文本，应在初始化时将可能使用的字符一并传给 `gfx.newFont()`。默认字体支持拉丁字符；显示中文需要换成包含对应中文字形的字体，初始化会检查缺字并明确报错。

字体、Shader 和柔光采样偏移仅在初始化时创建；渲染阶段不加载文件。动画时间来自 `eve_update(dt)` 累计秒数，传给 Shader 后生成连续扫光与确定性的轻微电流噪声。所有效果均通过字体渲染完成，不使用 SVG、手绘字母线段或预生成文字图片，也不依赖 3D Bloom。

## Shader 特效

`shaders/neon.frag` 直接采样字体图集的 alpha，保留字形抗锯齿；以屏幕 X 坐标计算整行青粉渐变，避免渐变在每个字形内重新开始。横向亮带每 4 秒扫过一次，电流噪声只做小幅亮度变化和短暂局部压暗。脚本在文字绘制前绑定 Shader，结束后恢复默认 Shader，背景与 UI 不受影响。

GLSL 源码和预编译 SPIR-V 均随示例提供。修改 Shader 后，在仓库根目录重新编译（需要 Vulkan SDK 的 `glslc`）：

```sh
glslc -fshader-stage=frag examples/neon-text/shaders/neon.frag -o examples/neon-text/shaders/neon.frag.spv
spirv-val examples/neon-text/shaders/neon.frag.spv
```

该自定义 Shader 使用 Vulkan SPIR-V 路径。`main.nut` 中 `declareFloat` 顺序必须与 Shader push constant 的 `time / textLeft / textWidth` 顺序一致。

字体授权见 `assets/fonts/NOTICE.txt`。

验证：`MIN_RUN_SECONDS=2 bash scripts/smoke_examples.sh neon-text`。

## MCP 截图

在仓库根目录启动：

```sh
build/macosx-debug/src/engine/eve run --mcp-port=17589 examples/neon-text
```

连接后调用 `eve_screenshot` 并传入 `path`。首次调用开启 GPU readback，可能返回“尚无已呈现帧”；等待一帧后重试。示例声明 `ui` 模块，并在每帧末尾调用 `ui.beginFrameAndRender()`，确保 MCP 调试覆盖层有有效的 ImGui 帧。AI 和控制台面板默认隐藏，可用 F9/F4 切换。
