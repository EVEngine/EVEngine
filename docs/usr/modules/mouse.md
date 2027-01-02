# 鼠标模块

[English](../../en/usr/modules/mouse.md)

**脚本入口：** `eve.Mouse()`

查询鼠标位置、按键、相对模式与可见性。

脚本的 `isDown`、`pressCount` 和 MCP 的 `mouse_button.button` 共用小写键名 `left`、`right`、`middle`、`x1`、`x2`。未知键名报错；旧数字编号仍有效。

## 基本用法

```squirrel
local mx = mouse.getX();
local my = mouse.getY();
if (mouse.isDown("left")) fireAt(mx, my);
```

## 对象关系与调用时机

`Mouse` 脚本绑定提供坐标、按键、可见性、抓取与相对模式。坐标位于窗口空间；世界命中测试需要用当前相机反变换。

## 目标导向指南

### 点击屏幕坐标中的对象

在更新阶段用 `getX()` / `getY()` 取得坐标，用 `isDown(button)` 判断按键；若摄像机有缩放或平移，先将窗口坐标反变换到世界坐标再做命中测试。

### 显示或隐藏游戏光标

用 `setVisible(bool)` / `isVisible()` 控制并查询光标可见性。

### 第一人称视角（相对模式）

```squirrel
local enabled = mouse.setRelativeMode(true);   // 光标锁定并隐藏，只报告相对移动
if (!enabled.ok) print(enabled.diagnostics[0].message + "\n");
local disabled = mouse.setRelativeMode(false); // 恢复绝对坐标
if (!disabled.ok) print(disabled.diagnostics[0].message + "\n");
```

相对模式下不要用 `setPosition` 回中再对 `getX()` 求差：Windows 上 warp 会注入反向位移，视角会先转再弹回。
每帧在 `eve_update` 里先调 `getMovementX()` 再调 `getMovementY()`（前者从 SDL 取相对位移并锁存 Y）。
`setGrabbed(bool)` / `isGrabbed()` 控制窗口鼠标抓取（平台行为差异见 `mouse/sdl/Mouse.cpp`）。

## 常见问题

- 旧脚本和 MCP 的右键数字编号不同；两处统一写 `"right"`。
- UI 已捕获鼠标仍触发游戏点击：先检查 `ui.wantCaptureMouse()`。
- SDL 在无聚焦窗口等情况下可能拒绝相对模式请求。`setRelativeMode()` 的结果用 `ok` 表示是否成功，用 `diagnostics` 报告失败原因。

## 使用要点

- 模块对象和它创建的资源对象应保存在全局或实体状态中，不要在每帧重复创建。
- 带 `update(dt)` 的系统应在 `eve_update` 调用；绘制方法应在 `eve_render` 调用。

**源码：** [`src/modules/mouse/`](../../../src/modules/mouse/)
**相关测试：** 在 [`test/`](../../../test/) 中搜索 `mouse`。

### 滚轮快照

`getWheelX()` / `getWheelY()` 返回最近一次完成的事件泵累计滚轮增量（浮点返回值，已统一 flipped 方向；SDL 2.0.18 及以上保留精细滚动，旧版只有整数滚轮事件）。同帧多次读取不消费输入；下一次无滚轮事件的泵完成后归零。仅在事件线程的更新阶段读取，UI 捕获的事件不进入游戏输入快照。

### 原生自定义光标

在平台事件线程调用 `Mouse::newCursor(image, hotx, hoty)`，传入 RGBA8 图像和图内热点。图像只借用到调用返回。调用方持有返回的光标，销毁它以前先移除当前绑定，且要在 Mouse 模块销毁前释放。创建成本随图像像素数增长，建议复用已创建的光标。缺少 Image 模块、输入无效或 SDL 拒绝创建时会抛出异常。

## module-interface: mouse

- 能力输入与输出：使用已有平台事件和 SDL 窗口接口。原生颜色光标可选使用低层 Image 模块。没有新增 capability。
- 数据与 Link：绑定中的光标由 Mouse 借用，系统光标由 Mouse 缓存拥有，颜色光标由调用方拥有。光标不持有 ImageData。
- 事件：滚轮读取已完成的事件泵快照，光标创建和替换同步完成，无新增回调。
- 脚本：`eve.Mouse()` 的输入绑定保持现有接口，颜色光标工厂是原生入口。
- 工具协议：没有 MCP 接口或持久化格式。
### `mouse.pressCount`

Counts button-down events. EV indices are 1 left, 2 right, 3 middle. The low-level MCP mouse injection accepts SDL indices (3 right, 2 middle). Read it in `eve_update`. Two taps in one host pump return 2, including taps already released. Repeated reads return the same count. The next pump replaces it, including while paused. Focus loss, soft restart and script reload clear old edges.
