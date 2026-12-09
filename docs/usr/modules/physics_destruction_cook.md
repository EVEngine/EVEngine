# 几何破碎离线构建（DestructionCook）

`physics_destruction_cook` 将几何输入处理为可实例化的破碎集合。资产制作阶段完成分块和连接结构准备，运行时由 [Destruction](physics_destruction.md) 创建实例并推进破碎模拟。

使用 `eve.DestructionCook()` 取得脚本入口。`fractureBoxes` 接受已有集合和分块设置。可用组或组件策略调整碎块和内聚参数，通过随机种子复现分块。检查构建结果后再读取骨块数或向已有 3D 物理世界创建实例。

网格资产的原生构建流程见 [Destruction 的离线构建说明](physics_destruction.md)。
