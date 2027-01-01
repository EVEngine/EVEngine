# 几何破碎表现（DestructionFx）

**脚本入口：** `eve.DestructionFx()`（slot `destructionFx`）

`physics_destruction` 的可选渲染卫星。核心 Instance 可在无 graphics 的构建中
`step`；需要骨块盒代理绘制或 Sleep 合批时再开本模块。

完整仿真 API 见 [`physics_destruction.md`](physics_destruction.md)。

## 基本用法

```squirrel
if (has_module("destructionFx")) {
    local fx = eve.DestructionFx();
    local created = fx.createRenderer(instance);
    if (!created.ok) throw created.status.summary;
    local renderer = created.value;
    renderer.setExteriorColor(0.62, 0.58, 0.52, 1.0);
    renderer.setInteriorColor(0.78, 0.42, 0.28, 1.0); // Detached
    renderer.setSleepColor(0.45, 0.45, 0.48, 1.0);
    // eve_render:
    gfx.clear();
    gfx.render3D();
    renderer.draw(gfx);
}
```

示例：[`examples/destruction-basic`](../../../examples/destruction-basic/)。

## 绑定与行为说明

### `DestructionFx`

- `createRenderer(instance)` 返回 Result。成功时 `value` 为脚本 VM 拥有的
  `GeometryCollectionRenderer`，渲染器观察 Instance 的存活状态。

### `GeometryCollectionRenderer`

- `draw(gfx)`：Attached 用外材色、Detached 用内材色逐骨块画盒代理；Sleeping
  按 `sleepBatchRevision` 合批

## 生命周期

- Renderer 借用 Instance 与 Graphics。Instance 销毁后 `getInstance()` 返回空，绘制报告失效。
  Graphics 退休时，准备过的网格及待绘的提交一起失效。
- 不跨帧保留 Body3D 裸指针；合批 Mesh 由 Graphics 拥有。

## 无物理世界的烘焙播放

`DestructionFx.createAnimationRenderer()` 返回 VM 拥有的渲染器 Result，不借用物理实例。
`preparePlayback(player, gfx)` 在加载阶段分配网格，返回 Result。
`submitPlayback(player)` 在每次 `gfx.render3D()` 前调用并检查 Result，复制当前时间及实例变换的采样结果，
不跨帧保留播放器引用。网格参与同帧正向、阴影和深度渲染；提交失败时禁用上一份提交。
提交成功后，同一渲染器会拒绝替换网格或改用即时碎片绘制，直到正向 pass 消费这份提交。
不同场景实例各自持有播放器和渲染器，播放器可以共享一份冻结片段。

```squirrel
local prepared = clip.createPlayback();
if (!prepared.ok) throw prepared.status.summary;
local playback = prepared.value;
local created = destructionFx.createAnimationRenderer();
if (!created.ok) throw created.status.summary;
local renderer = created.value;
local ready = renderer.preparePlayback(playback, gfx);
if (!ready.ok) throw ready.status.summary;
// eve_update(dt): 检查 playback.advance(dt) 的 Result。
// eve_render(): 检查 renderer.submitPlayback(playback)，然后 gfx.render3D()。
```

该提交路径要求片段包含几何。历史盒片段仍通过 `drawAnimation(clip,gfx,seconds,x,y,z)`
在活动 3D pass 中绘制。`prepareAnimation(clip,gfx)` / `submitAnimation(clip,seconds,x,y,z)`
保留旧调用兼容；新实例播放使用上述播放器接口管理时间和完整刚体变换。

## module-interface: physics_destruction_graphics

- 能力输入为空。调用方显式传入 Graphics、Instance 或 Playback。模块不提供 Capability 注册项。
- 数据与 Link 面由 GeometryCollectionInstance 掌握仿真，Graphics 掌握 GPU 资源，渲染器拥有颜色表、
  准备后的批次和当帧采样。借用 Instance 有存活检查，Graphics 退休撤销网格缓存和待绘提交。
- 事件与阶段由 RenderSystem3D 正向、阴影和深度绘制贡献接缝负责。正向 pass 消费提交，
  渲染器销毁时注销贡献，深度 dispatcher 只观察弱引用。热路径无模块名查找。
- 脚本面通过 `DestructionFx` 工厂返回公共 Result 及 VM 拥有的渲染器。调用方先检查 `ok`。
- 工具协议面无独立 MCP 工具或持久状态。连续动画播放依赖调用方注入时间，网格准备按几何摊销，
  帧提交复用已分配网格和 CPU scratch。
