# 空间索引模块

**脚本入口：** `eve.Spatial()`

## 这篇解决什么

- **问题**：视口/拾取裁剪、按矩形或圆/球做邻近宽相（只要 id + 包围盒，不拥有实体）。
- **入口**：`eve.Spatial()` 工厂 → `newQuadTree` / `newSpatialHash2D` / `newOctree` / … → `insert`/`update`/`remove` → `queryRect` / `queryCircle` / `querySphere` 等。
- **成本**：`costClass=scales`，`scalesWith=cellVisits,resultCount`；全表枚举实体是 `scalesWith=worldSize`。
- **不要**：用全表扫描实体列表代替索引查询；也不要把本模块当成玩法选目标的完整方案——带阵营/标签/排序的候选查询用 [sensing](sensing.md)。
- **相关**：玩法「附近谁能打」走 sensing；这里只做空间宽相。热点见 [profiler](profiler.md) / `eve_profiler_hotspots`。

提供四叉树、八叉树、空间哈希与空间二分树（及其二维/三维版本），用于快速判断元素是否落在视口、拾取区或邻近范围内。

## 基本用法

```squirrel
local spatial = eve.Spatial();
local tree = spatial.newQuadTree(0, 0, 2048, 2048);

tree.insert(1, 100, 100, 132, 132);   // id + AABB
tree.insert(2, 400, 200, 432, 232);

local n = tree.queryRect(90, 90, 200, 200);
for (local i = 0; i < tree.getResultCount(); i++) {
    local id = tree.getResultId(i);
    // 用 id 查自己的实体 / 地图对象
}
```

## 对象关系与调用时机

`Spatial` 只做工厂；真正持有数据的是 `QuadTree` / `Octree` / `SpatialHash2D` / `SpatialHash3D` / `BSPTree2D` / `BSPTree3D`。  
索引里只存整数 `id` 与包围盒，不拥有实体。物体移动时调用 `update`；销毁时 `remove`。查询结果写在该索引对象内部，下一次 `query*` 会覆盖。

## 目标导向指南

### 地图视口裁剪

用地图世界范围创建 `QuadTree` 或 `SpatialHash2D`，把可交互对象 / 装饰物 id 与 AABB 插入；每帧用相机可见矩形 `queryRect`，只更新或绘制命中 id。

### 3D 场景邻近查询

用场景包围盒创建 `Octree` 或 `SpatialHash3D`；用 `querySphere` 找玩家附近可交互体，再做精确逻辑。

### 结构怎么选

- 物体大小接近、移动多：优先 `SpatialHash2D` / `SpatialHash3D`（调好 `cellSize`）
- 大地图静态或半静态：`QuadTree` / `Octree`
- 需要沿轴二分剪枝：`BSPTree2D` / `BSPTree3D`

## 常见问题

- 把 `procgen` 的 `dungeon.bsp` 当成空间查询树——那是地牢生成，不是本模块。
- 忘记在物体移动后 `update`，导致查询仍命中旧位置。
- `getResultId` 在新的 `query*` 之后仍使用旧循环变量——结果缓冲已被覆盖。
- 根包围盒过小：树/BSP 构造时给出的世界范围应覆盖所有可能插入的 AABB。

## 绑定与行为说明

- 模块：`getName()`、`newQuadTree()`、`newOctree()`、`newSpatialHash2D()`、`newSpatialHash3D()`、`newBSPTree2D()`、`newBSPTree3D()`
- 共用：`clear()`、`insert()`、`remove()`、`update()`、`contains()`、`getCount()`、`getResultCount()`、`getResultId()`
- 2D 查询：`queryPoint()`、`queryRect()`、`queryCircle()`
- 3D 查询：`queryPoint()`、`queryAABB()`、`querySphere()`
- 树/BSP：`getMinX/Y[/Z]`、`getMaxX/Y[/Z]`、`getMaxDepth()`、`getMaxPerNode()`
- 哈希：`setCellSize()`、`getCellSize()`

树的根边界控制空间划分。索引仍保留越过根边界的条目，查询可以从根范围外命中它。空间哈希每次最多访问 1,048,576 个单元。超出单元坐标范围或遍历预算的插入及更新返回 `false`，查询抛出异常并保留上次结果。调整单元大小会用现有条目重建索引，失败时保留旧索引与上次查询结果。

## module-interface: spatial

- 能力输入与输出：本模块不查询或发布 capability。索引由调用方直接创建并独立使用。
- 数据与 Link：条目 ID 由调用方分配，无 ECS 或持久实体关系。索引拥有 AABB 与最近一次查询结果。
- 事件：修改和查询同步执行，无回调或事件发布。调用方负责同一索引的线程串行访问。
- 脚本：六种 `eve.Spatial()` 工厂返回由 VM 回收的索引。C++ 工厂的返回值由调用方持有。
- 工具协议：无 MCP 或跨进程格式。

## 使用要点

- 模块对象和索引对象应保存在全局或实体状态中，不要每帧重建整棵树（除非批量替换世界）。
- `id` 由脚本自定义，保持稳定即可；不要假设与 ECS 实体句柄自动同步。
- 参数约束与默认值以头文件及 `addFunc` 绑定为准。

**源码：** [`src/modules/spatial/`](../../../src/modules/spatial/)  
**设计文档：** [`docs/dev/空间索引模块设计.md`](../../dev/空间索引模块设计.md)  
**相关测试：** [`test/integration/render-presentation/render_presentation_graphics_voxel_face_dir_tests.cpp`](../../../test/integration/render-presentation/render_presentation_graphics_voxel_face_dir_tests.cpp)

## 补充绑定参考

参数与接收者见 [源码生成参考](spatial/api-reference.md)，使用前先确认本章的前置条件与生命周期。
