# 物理后端与离线重放

`physics_backend` 提供共享的固定步进契约和烘焙资产运行时。游戏创建刚体、执行场景查询时从 [Physics](physics.md) 进入。只需播放已烘焙轨道时，可选择 `physics-bake-only` 或带脚本投影的 `physics-bake-script-only` 构建配置。

脚本宿主通过 `physics.bake()` 加载已有刚体、变形或粒子资产，通过 `physics.bakeRecording()` 开始采集。准备、加载和保存阶段检查返回结果，并安排在帧循环外。绘制使用独立的 [烘焙表现模块](physics_bake_graphics.md)。

资产身份、轨道与播放器生命周期见 [物理烘焙总览](physics_bake.md)。
