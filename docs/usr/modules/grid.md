# 统一网格（Grid）

C++ 共用工具，随 `EVCommon` 构建。脚本可通过 `map` 和 `building` 使用网格。

`grid` 是引擎共用的网格**拓扑与投影**层：定义格子尺寸/间距/原点/拓扑
（orthogonal / isometric / staggered / hexagonal）以及"格子 ↔ 世界坐标"的
换算，供 Tilemap 和建筑放置复用，避免各模块各写一套坐标换算。

## 绑定与行为说明

### `GridConfig`（[GridConfig.h](../../../src/engine/common/grid/GridConfig.h)）

- `cellW / cellH`：格子宽高；`cellGapX / cellGapY`：格子间距。
- `originX / originY`：原点偏移。
- `topology`：`"orthogonal"` / `"isometric"` / `"staggered"` / `"hexagonal"`。
- `axes`：2D 平面（`"xy"` / `"xz"`）——3D 建筑放置用 `xz`，Y 为高度。

### `GridProjection`（[GridProjection.h](../../../src/engine/common/grid/GridProjection.h)）

- `cellToWorld(cfg, cx, cy)`：返回平面坐标 `PlanarPoint`。
- `cellToDepthY(cfg, cx, cy)`：等距/交错地图的绘制深度（Y 排序）。
- `worldToCell(cfg, px, py, ...)`：返回整数格子坐标 `CellCoord`。

## 生命周期

- `GridConfig` 是值类型，随 `map.TileLayer` / `building.PlacementWorld` 持有；
  不建模块实例、不注册到 `eve` 表。
- 脚本侧通过 `map`（`TileLayer`）和 `building`（`PlacementWorld.setGridPlane`）
  间接使用本层；直接做网格运算的 C++ 模块按需 `#include "common/grid/GridProjection.h"`。
