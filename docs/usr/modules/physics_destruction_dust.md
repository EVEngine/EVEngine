# 几何破碎扬尘（DestructionDust）

可选模块 `physics_destruction_dust` 提供扬尘的体积流体缓存与渲染对接。已捕获的扬尘可以重复播放，几何碎块仍由 [Destruction](physics_destruction.md) 和 [DestructionFx](physics_destruction_graphics.md) 管理。

用 `eve.DestructionDust()` 初始化模块，再用 `eve.CollapseDust()` 创建缓存。对同一缓存按时间调用 `capture` 采集体积流体状态，通过 `save` 和 `load` 持久化，播放时用 `present` 将采样写入目标流体。捕获源与回放目标都须有效。深度相关表现需要先准备深度资源，再更新渲染所需的深度纹理或雾状态。缓存操作失败时先检查返回的诊断，再继续播放或渲染。
