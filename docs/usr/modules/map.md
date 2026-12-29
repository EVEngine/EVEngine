# Tilemap模块

原生 `Pathfinder::captureNavigationGrid()` 显式捕获不可变拥有型导航输入，保留尺寸、拓扑、
hex 布局、成本与方向掩码。捕获在暂存 Grid 上同步 Layer，失败不改 live Grid 或旧捕获。
内容相同复用捕获及其版本；数据在 Pathfinder 销毁后仍有效。span 借用捕获数据，
须保持至少一个持有该捕获的 snapshot 存活；重新赋值会释放原捕获。
此接口为上层组合适配器服务，未引入 map 到 crowd 的依赖或持久格式。

**脚本入口：** `eve.Map()`

创建或载入 TileLayer，设置瓦片、投影、图层并提交渲染；可用 Pathfinder 做格子寻路与群体 Flow Field，用 Fov 做动态视野与探索记忆。

## 基本用法

```squirrel
local map = eve.Map();
local layer = map.newLayerFromFile("maps/level.json");
layer.setTile(2, 3, 7);
map.update(dt);
map.render(gfx);
```

## 对象关系与调用时机

`Map` 聚合 TileLayer 并统一更新/渲染；TileLayer 保存网格、投影、origin、层级和图集资源。JSON loader 把 Tiled 数据映射到这些对象。寻路在格子索引空间进行，与投影解耦；需要世界坐标时对路径点调用 `tileToWorld*`。

## 目标导向指南

### 载入 Tiled 地图

把 JSON 和图集放在游戏目录，用 `newLayerFromFile(path)` 创建层；初始化后设置 origin、layer 和 visible。每帧 `map.update(dt)`，渲染时 `map.render(gfx)`。

产品内容应使用 `loadFromFileWithObjectContract(path, contractJson)`。它先在候选区解析地图，再按
`eve.map.object-contract` version 1 校验对象类型、唯一名称、自定义属性的必填性、类型、范围和枚举；
只有全部通过才替换当前图层与对象缓存。返回值是结构化 Result（`ok/status/value`），失败时当前可玩
场景保持不变。契约可以禁止未知对象类型和未知属性，从而在地图加载边界捕获拼写错误和不完整 portal：

```squirrel
local contract = readTextFile("data/world-object-contract.json");
local loaded = map.loadFromFileWithObjectContract("maps/village.json", contract);
if (!loaded.ok) print(loaded.status.summary + "\n");
else {
    local layer = map.getLayer(0);
    // 构建寻路、碰撞和游戏对象投影
}
```

契约属性规则支持 `kind: string|int|number|bool`、`required`、数值 `min/max` 与字符串 `enum`。
对象几何必须为有限数，宽高不得为负；默认要求对象名称非空且唯一。契约只负责通用结构准入，诸如
“朝向必须恰有一个非零分量”之类跨字段领域规则仍由项目在发布游戏状态前校验。

### 运行时修改瓦片

先用地图坐标换算接口把世界位置转成格子，再 `setTile(x, y, gid)`；批量生成地图时先 resize，再填充，避免重复重建图层。0 通常表示空瓦片。

`fillRect(x, y, width, height, gid)` 会裁剪到地图边界，并把整次区域修改发布为一个 revision。绑定到图层的 Pathfinder 与 Fov 会在下一次查询或 `compute()` 时根据 revision 自动同步；通常不再需要手动调用 `syncFromLayer()`。

```squirrel
layer.fillRect(8, 8, 16, 12, 4);
print(layer.getRevision() + " chunks=" + layer.getNonEmptyChunkCount() +
      "/" + layer.getChunkCount() + " size=" + layer.getChunkSize() + "\n");
```

地图内部以 32×32 chunk 建立空间索引。带 Camera2D 的正常 `map.render(gfx)` 会先按视口剔除 chunk；可通过 `map.getLastVisitedChunkCount()`、`map.getLastVisitedCellCount()` 和现有的可见瓦片统计检查本帧工作量。

### TileSet v2 数据、动画与 terrain

运行时可以逐帧建立动画，并为 GID 写入保留类型的自定义数据：

```squirrel
layer.clearTileAnimation(20);
layer.addTileAnimationFrame(20, 21, 100);
layer.addTileAnimationFrame(20, 22, 140);
print(layer.getTileAnimationFrameCount(20) + "\n");

layer.setTileDataString(20, "biome", "marsh");
layer.setTileDataNumber(20, "damage", 2.5);
layer.setTileDataBool(20, "wet", true);
print(layer.getTileDataType(20, "damage") + " " +
      layer.getTileDataString(20, "biome") + " " +
      layer.getTileDataNumber(20, "damage") + " " +
      layer.getTileDataBool(20, "wet") + "\n");
```

terrain rule 使用 8 位邻接掩码（从西北开始顺时针）。绘制一个 terrain 会重新解析目标及其一格邻域：

```squirrel
layer.clearTerrainRules();
layer.setTerrainRule(30, 1, 0);       // 孤立草地
layer.setTerrainRule(31, 1, 1 << 3);  // 东侧相连
layer.paintTerrain(4, 4, 1);
print(layer.getTerrain(4, 4) + "\n");
```

Tiled JSON 的 `animation`、typed `properties`、`wangsets` 与无限地图 `chunks` 可直接导入。地图可以引用多个外部 JSON `.tsj` 或 XML `.tsx` tileset；每个 atlas 按地图中的 `firstgid` 选择，图片路径相对 tileset 文件解析。外部 tileset 也会加入热重载依赖。无限地图当前会按已存在 chunk 的包围盒规范化为运行时图层，并把负 chunk 坐标折算进图层 origin。

Tile properties 中的 `walkable`、`cost`、`enterMask`、`exitMask` 会进入统一导航资料。方向位为 `N=1, E=2, S=4, W=8`；寻路同时检查源格的 `exitMask` 和目标格的反向 `enterMask`。没有声明时四向均允许。这样悬崖边、单向台阶和墙口不需要再维护一份独立的 Pathfinder 阻挡表。

### 组合项目自己的 2.5D 资产工作流

独立 PNG、特殊 pivot 或不规则 atlas 不要求采用引擎内置成品导入器。项目工作流只需生成 `eve.tileset/1` manifest，运行时载入：

```squirrel
local layer = map.newLayer(32, 32, 150, 75);
layer.applyConfig(@"{""orientation"":""isometric""}");
layer.loadTilesetManifest("assets/tiles.tileset.json");
```

每个 GID 可声明 `region`、`pivot`、`sortBias`、`footprint`、`walkable`、`cost` 与项目自定义字段。规则 atlas GID 仍走原路径。参考阶段管线位于 `tools/tile-pipeline/`，可用项目 Python 插件替换任一步；详见 `docs/dev/可组合2.5D-TileSet资产管线.md`。

逻辑格尺寸和渲染间距相互独立：

```squirrel
layer.setRenderSpacing(1.12, 1.12); // 相对逻辑 tile 尺寸
layer.setCellGap(8.0, 4.0);         // 或直接指定世界像素间隔
local gapX = layer.getCellGapX();
local gapY = layer.getCellGapY();
local spacingX = layer.getRenderSpacingX();
local spacingY = layer.getRenderSpacingY();
```

间距同时用于正反坐标换算、拾取和深度排序，但不改变 GID、寻路邻接关系或移动成本。JSON 配置可使用 `"renderSpacing":[1.12,1.12]` 或 `"cellGap":[8,4]`。

需要互相产生 2.5D 遮挡的地面、角色和建筑应使用相同的 `layer`，使统一队列按脚点深度排序。`layer` 是 HUD、前景遮罩等用途的硬排序屏障；同格内的细微顺序使用 TileSet `sortBias`。

### 单体寻路（A*）

```squirrel
local pf = map.newPathfinder(layer);
pf.setTopology("auto");   // ortho4 / ortho8 / hex；auto 按 orientation
pf.blockGid(1);           // 墙 GID
local path = pf.findPath(sx, sy, gx, gy);
if (path.getLength() > 0) {
    local x = path.getX(0);
    local y = path.getY(0);
}
```

正交/等距默认四向；`setDiagonal(true)` 后 `auto` 升为八向。交错/六角地图 `auto` 为 `hex`。

### 群体寻路（同目标 Flow Field）

多单位前往同一格时，建一次势场再各自跟随，避免每人跑一遍 A*：

```squirrel
local field = pf.buildFlowField(gx, gy);
local p1 = pf.followFlow(field, ax, ay);
local p2 = pf.findGroupPath(bx, by, gx, gy); // 内部复用缓存场
local nx = field.nextX(ax, ay);
local ny = field.nextY(ax, ay);
```

自定义网格（不绑 TileLayer）：`map.newPathfinderSize(w, h)`，再用 `setBlocked` / `setCellCost`。

### 动态视野（FOV / 战争迷雾）

格子可见性与探索记忆；遮挡（opaque）与寻路可行走（walkable）分开配置。默认算法为 recursive shadowcasting；可选 `raycast` / `permissive` / `rectangle`。模式：`grid2d`（默认）、`heightmap`、`volume`。拓扑：`ortho` / `hex`。

```squirrel
local fov = map.newFov(layer);
fov.setBlockEmpty(false);
fov.blockOpaqueGid(1);
fov.setRadiusMetric("chebyshev");
fov.setTopology("auto"); // 或 "hex"
local id = fov.addRevealer(sx, sy, 8);
// 软 RPG 挂钩：游戏自行读取 actor 属性后写入
fov.setRevealerPerception(id, actor.getFinalAttribute("perception"));
fov.setPerceptionRadiusScale(0.25);
fov.setDetectionMargin(0.0);
fov.compute();
if (fov.canDetect(id, tx, ty, targetStealth)) { /* 可见且感知足够 */ }
local tex = fov.buildMaskTexture(gfx); // RGBA8 FoW 遮罩，调用方拥有
// 大地图云雾呈现见 gfx.newMapFog()（examples/map-fog）：R=解锁、G=选中、B=溶解
```

自定义网格：`map.newFovSize(w, h)` + `setOpaque`。移动观察者后再次 `compute()`；无变更时 `isDirty()` 为 false，`compute` 会跳过。离开视野的格子保留 `explored`，可用 `clearMemory()` 清空。

高度场：

```squirrel
fov.setMode("heightmap");
fov.setElevation(4, 1, 2.0);
fov.setCliffBlock(1.0);
```

体素 3D：

```squirrel
local fov3 = map.newFovVolume(32, 32, 8);
fov3.setOpaque3(4, 4, 2, true);
fov3.addRevealer3(4, 4, 1, 10);
fov3.setVerticalRange(4);
fov3.compute();
fov3.isVisible3(8, 4, 1);
```

### Dual Grid（双网格）

Tiled **没有**原生 dual-grid；在编辑器里画逻辑填充层，运行时解算显示层。支持正交 / 等距 / 交错 / 六角：掩码按格子索引采样，显示层继承投影参数并施加对应半步 origin 偏移。

```squirrel
local map = eve.Map();
local logic = map.newLayer(16, 12, 32, 32);
local display = map.newLayer(1, 1, 32, 32);
// display.setTileset(tex, 1, 4);  // 4×4 的 15-tile 图集
logic.setTile(3, 4, 1);
map.resolveDualGrid(logic, display);  // 半步偏移 + 15 片选瓦
// map.dualGridOffsetX(logic) / dualGridOffsetY(logic) 可查偏移量
```

`resolveDualGridFilled(logic, display, filledGid)` 只把指定 GID 当作填充。逻辑层可继续用于碰撞 / 寻路；默认会 `setVisible(false)`。

### 碰撞几何

`publishCollision(layer)` 会把 `setTileMetadata(..., walkable=false)` 标记的正交瓦片贪心合并成世界坐标矩形，减少静态碰撞体数量；已注册的物理/项目适配器会通过 `ITileCollisionSink` 一次性收到替换后的几何。没有适配器时仍可读取矩形，自行创建物理夹具：

`setTileNavigationProfile(gid, walkable, cost, enterMask, exitMask, opaque, semanticFlags)`
是同行性、碰撞与视野遮挡的统一画像。`Pathfinder`/Flow Field 使用 walkable、cost 与四向
enter/exit mask，`publishCollision` 使用不可通行状态或 Tiled tile object collision，`Fov`
使用 opaque；三者随同一 tile revision 自动失效，避免分别维护“可走”和“墙体”两套事实。

## 生产级自动贴图

逻辑 terrain grid 是权威数据，GID 只是派生显示结果。先定义 family 与精确 8 邻域规则，再由
point/rectangle/fill/erase 操作只重算 dirty region 外扩一格：

```nut
layer.defineAutotileFamily(1, "shore", 1337) // terrain | shore | wall | waterfall
layer.setAutotileRule(101, 1, neighborMask, 1) // gid, terrain, exact mask, weight
layer.paintTerrain(4, 3, 1)
layer.paintTerrainRect(2, 2, 8, 5, 1)
layer.fillTerrain(1)
layer.eraseTerrainRect(5, 2, 2, 1)
```

同一 mask 可配置多个带权变体；选择由 family seed、terrain 与坐标确定，不依赖时间或容器遍历
顺序。`wall` 解析四个正交邻居，`waterfall` 解析上下连续性，因此可以稳定表达墙顶/墙身/墙脚
以及瀑布口/循环水体/水花脚；动画仍使用 `addTileAnimationFrame`。完整的无素材示例位于
`examples/autotile-production`。

## Tiled 与 RPG Maker MV/MZ

Tiled JSON/TMJ 支持 embedded tileset、外部 TSJ/TSX、多 tileset、无限 chunk、嵌套 group、
typed properties、animation、Wang connectivity、水平/垂直/对角 transform flags，以及 tile
objectgroup 的矩形/多边形包围盒碰撞。外部引用相对 map/tileset 文件解析并参与 hot reload。
导入失败会恢复 Config、Tiles、Tileset、Draw 与 Resource 的旧快照，不留下半更新状态。

C++ 可直接导入 RPG Maker 工程，无需启动 RPG Maker：

```cpp
auto result = eve::map::importRpgMakerMap("data/Map001.json", "data/Tilesets.json", "RPG Maker MZ");
if (!result) {
    // inspect result.error() / diagnostic domain_code
} else {
    auto receipt = std::move(result).value();
    auto *navigation = receipt.navigationLayer;
}
```

适配器读取 A1-A5/B-E sheet、四个 tile plane 与 shadow plane，按 MV/MZ 官方 quarter-tile
table 解码 A1 水面/瀑布动画、A2 地面、A3 屋顶/墙、A4 墙顶/墙身。`navigationLayer` 把
passage、四方向 passage、star overlay、ladder、bush、counter、damage floor 与 terrain tag
合成为单一隐藏画像；源文件不会被修改，`Resource.sourceEngine/sourceVersion` 会记录来源。

```squirrel
local count = map.publishCollision(layer);
for (local i = 0; i < count; ++i) {
    local x = map.getCollisionRectX(i);
    local y = map.getCollisionRectY(i);
    local w = map.getCollisionRectWidth(i);
    local h = map.getCollisionRectHeight(i);
}
```

当前自动合并只支持正交层；等距、交错和六角层返回 0，项目应使用多边形适配器，避免把菱形误近似成轴对齐矩形。

#### 用脚本接管碰撞几何

`ITileCollisionSink` 这条插座**可以由脚本提供**——不需要写任何 C++：脚本建层、发布 sink、
`publishCollision` 派发，几何直接进脚本自己的物理世界。

```squirrel
local map = eve.Map()

class MyCollision {
    function replaceTileCollision(payload) {
        // payload.layer.id / payload.layer.generation ← 与 layer.getEntityId()/getEntityGeneration() 同一对数
        for (local i = 0; i < payload.rects.len(); ++i) {
            local r = payload.rects[i]
            addMyBox(payload.layer.id, r.x, r.y, r.width, r.height)
        }
    }
}

local layer = map.newLayer(32, 32, 16, 16)
local published = eve.provider.publishFor("ITileCollisionSink", "game.collision", MyCollision())
if (!published.ok) print("publish failed: " + published.code + "\n")

map.publishCollision(layer)   // 每次重建几何都会调用上面的方法一次，传整批矩形
eve.provider.unload("game.collision")
```

- **身份**：`payload.layer` 是稳定身份（ECS 槽位 + 换代号），不是指针。用
  `layer.getEntityId()` / `layer.getEntityGeneration()` 与它比，就能在一张地图多层发布时认出
  自己那一层；槽位被复用会换代号，所以旧引用可以被认出来并忽略。
- **一次一条**：一次派发给的是**整层**的矩形（贪心合并之后），不是逐瓦片回调；`rects` 是
  `{x, y, width, height}` 的表数组，坐标系是世界坐标，与 `getCollisionRectX()` 那组读取器一致。
- **失败看得见**：接口是通知（不是事务），所以脚本抛错或没实现该方法时不会静默——会往 `eve.log`
  写一行 `warn`，原生侧还能用 `eve::map::scriptTileCollisionSinkFailures()` 读到累计次数（诊断与
  测试用）。地图自己的矩形表始终是权威，sink 失败不改动它。
- 原生 sink 与脚本 sink 可以同时在位：派发按 listener 优先级依次进行。


## 常见问题

- GID 与图集编号混淆：0 为空，其余值遵循 tileset 映射；默认空瓦片不可走（`setBlockEmpty`）。
- 世界坐标直接作为 tile 索引：先做投影换算。
- 修改 JSON 后未启用 watch/autoReload。
- 期望 Tiled 直接导出 dual-grid 显示层：不支持；用逻辑层 + `resolveDualGrid`。
- 寻路失败：`getLength()==0`（越界、不可走或不可达），不是抛异常。

## 绑定与行为说明

- `findObjectByName(name)`：返回第一个同名对象的临时索引；不存在返回 `-1`。
- `findObjectAt(x, y, type)`：返回包含该点的第一个对象；空 `type` 接受任意类型，点对象要求坐标精确匹配，不存在返回 `-1`。
- `getLastVisibleTileCount()`、`getLastCustomVisualCount()`、`getLastAtlasCount()`
- `publishCollision()`、`getCollisionRectCount()`、`getCollisionRectX()`、`getCollisionRectY()`、`getCollisionRectWidth()`、`getCollisionRectHeight()`
- `getObjectWidth()`、`getObjectX()`、`getObjectY()`、`getTile()`、`getTileHeight()`、`getTileWidth()`、`getTilesetColumns()`、`getTilesetFirstGid()`
- `getTilesetTexture()`、`getX()`、`getY()`、`getEntityId()`、`getEntityGeneration()`、`isVisible()`、`loadConfig()`、`loadFromFile()`、`newLayer()`、`newLayerFromFile()`
- `newPathfinder()`、`newPathfinderSize()`、`newFov()`、`newFovSize()`、`newFovVolume()`
- `pollConfigs()`、`reloadConfig()`、`render()`、`resize()`、`resolveDualGrid()`、`resolveDualGridFilled()`、`setAutoReload()`、`setCamera()`、`setCanvas()`、`setLayer()`
- `setOrigin()`、`setTile()`、`setTileSize()`、`setTileset()`、`setTilesetTileSize()`、`setTileVisual()`、`setVisualScale()`、`getVisualScaleX()`、`getVisualScaleY()`、`setTileMetadata()`、`clearTileVisuals()`、`getTileVisualCount()`、`loadTilesetManifest()`、`setTint()`、`setVisible()`、`setReceiveLight()`、`getReceiveLight()`、`tileToWorldX()`
- `tileToWorldY()`、`update()`、`worldToTileX()`、`worldToTileY()`、`dualGridFrame()`、`dualGridMaskAt()`、`dualGridOffsetX()`、`dualGridOffsetY()`、`lastDualGridError()`

Pathfinder：`setTopology`、`getTopology`、`setDiagonal`、`blockGid`、`unblockGid`、`clearBlockedGids`、`setBlockEmpty`、`setBlocked`、`isWalkable`、`setCellCost`、`getCellCost`、`syncFromLayer`、`findPath`、`keepsPathOpen`、`keepsPathOpenFootprint`、`buildFlowField`、`followFlow`、`findGroupPath`、`invalidateCache`

Path：`getLength`、`getX`、`getY`、`getTotalCost`

FlowField：`getWidth`、`getHeight`、`getGoalX`、`getGoalY`、`costAt`、`nextX`、`nextY`、`isReachable`

Fov：`getWidth`、`getHeight`、`getDepth`、`setMode`、`getMode`、`setAlgorithm`、`getAlgorithm`、`setRadiusMetric`、`getRadiusMetric`、`setTopology`、`getTopology`、`setCornerPeek`、`blockOpaqueGid`、`unblockOpaqueGid`、`clearOpaqueGids`、`setBlockEmpty`、`setOpaque`、`isOpaque`、`setOpaque3`、`isOpaque3`、`syncFromLayer`、`setElevation`、`getElevation`、`setCliffBlock`、`setEyeOffset`、`setVerticalRange`、`addRevealer`、`addRevealer3`、`removeRevealer`、`clearRevealers`、`setRevealerPosition`、`setRevealerPosition3`、`setRevealerRadius`、`setRevealerFacing`、`clearRevealerFacing`、`setRevealerEnabled`、`getRevealerCount`、`setRevealerPerception`、`getRevealerPerception`、`setPerceptionRadiusScale`、`setDetectionMargin`、`getEffectiveRadius`、`canDetect`、`canDetect3`、`markDirty`、`isDirty`、`compute`、`isVisible`、`isExplored`、`isVisible3`、`isExplored3`、`getState`、`getState3`、`clearMemory`、`resetVisibleOnly`、`getMaskValue`、`getMaskByte`、`getMaskValue3`、`getMaskByte3`、`buildMaskTexture`、`buildMaskTextureSlice`

## 使用要点

- 模块对象和它创建的资源对象应保存在全局或实体状态中，不要在每帧重复创建。
- 对象索引只在当前对象缓存内有效；地图加载、热重载或 `setObjects` 后应按稳定名称重新查询，不能把索引写入存档。
- Tiled object 的 `properties` 会按名称排序并投影为 owning UTF-8 文本，可用
  `getObjectPropertyCount` / `getObjectPropertyName` / `hasObjectProperty` /
  `getObjectProperty(index, name, defaultValue)` 查询。数值和布尔值由玩法边界按自己的 schema 再解析与校验；
  热重载后同样必须重新按对象名查询，不能保存属性索引。
- `newLayerFromFile` / `loadFromFile` 采用事务式场景替换：加载失败保留当前图层和对象缓存；
  成功后清空并隐藏被替换图层，再发布新图层与对象缓存。这使传送门和场景切换不会因坏资源把当前场景清空。
- 带 `update(dt)` 的系统应在 `eve_update` 调用；绘制方法应在 `eve_render` 调用。

**源码：** [`src/modules/map/`](../../../src/modules/map/)
**设计：** [`docs/dev/寻路系统设计.md`](../../dev/寻路系统设计.md)、[`docs/dev/动态视野系统设计.md`](../../dev/动态视野系统设计.md)
**相关测试：** [`test/integration/asset-import/asset_import_graphics_tests.cpp`](../../../test/integration/asset-import/asset_import_graphics_tests.cpp)、[`test/map_path.cpp`](../../../test/map_path.cpp)、[`test/integration/render-presentation/render_presentation_graphics_hex_level_simulation_tests.cpp`](../../../test/integration/render-presentation/render_presentation_graphics_hex_level_simulation_tests.cpp)、[`test/integration/render-presentation/render_presentation_graphics_hex_level_simulation_tests.cpp`](../../../test/integration/render-presentation/render_presentation_graphics_hex_level_simulation_tests.cpp)、[`test/integration/file-io/file_io_graphics_hex_level_data_tests.cpp`](../../../test/integration/file-io/file_io_graphics_hex_level_data_tests.cpp)
**示例：** [`examples/hex-levels/`](../../../examples/hex-levels/)

### GID 与混合地形编辑

`setTile`、`fillRect`、`fill` 保留完整 32 位 GID。高位携带 Tiled 翻转标志时，C++ `int` 可能为负；使用 `0` 擦除，不要把负值当作空格。

`paintTerrain` / `paintTerrainRect` 解析邻域时保留没有逻辑地形归属的普通 tile。`eraseTerrainRect` 只清空指定矩形并重新解析附近地形，不清空矩形外的普通装饰。

编辑文档的格式支持与运行时 importer 不同，见 [Tilemap 编辑文档与格式读写](../../dev/top-down-level-format.md)。

## 补充绑定参考

参数与接收者见 [源码生成参考](map/api-reference.md)，使用前先确认本章的前置条件与生命周期。


原生 `getNavigationChangeStamp()` 返回 O(1) 失效提示：配置编辑计数和已绑定 TileLayer 的
tile revision。它不复制/同步网格；计数不同只说明需要重新捕获，不承诺内容变化。
`captureNavigationGrid()` 的内容版本仍是拥有型快照权威。RTS 表面跟踪使用前者跳过未变化帧，
用后者识别同值编辑。两种版本均是进程内状态，不可作为跨进程持久身份。


## Tiled 生成区域的一次性导入计划

原生 `spawn_editor::PreparedTiledSpawnImport` 提供准备 → 预览 source/importedIds → 显式 commit 的几何导入后端，声明见 `map/spawn/editor/TiledSpawnImport.h`。它处理有限正交 Tiled JSON；对象 ID、像素坐标及顺时针 rotation 的语义遵循 [Tiled JSON 格式](https://doc.mapeditor.org/en/stable/reference/json-map-format/)。正式编辑器宿主的入口/界面仍需接入，不能把这个原生接口当成已有文件导入按钮。

`eve.spawn` 类型及属性是引擎约定。例如 objectgroup 中的对象：

```json
{
  "id": 42,
  "type": "eve.spawn",
  "point": true,
  "x": 96,
  "y": 64,
  "properties": [
    {"name": "eve.spawn.instance", "type": "string", "value": "north"}
  ]
}
```

该引用要求当前 sidecar 已有稳定实例 north；导入只替换 region，模板、激活、预算相关覆盖等仍由 sidecar 独占。`eve.spawn.template`、`eve.spawn.activation` 等配置属性明确拒绝，避免配置双写。无引用的新对象由宿主提供 canonical 创建默认字段（template/activation/inactive_policy/unload_policy/可选 overrides，不含 id/region）；没有默认字段时不能猜测创建。已有生成 ID 重新导入也保留其 sidecar 配置。

新身份为 `tiled.<源 AssetGuid>.<Tiled object ID>`；UUID 必须是源资产稳定身份，不能使用文件路径、数组下标或对象 name 代替。对象改名/重排不改 ID；重新导入按 ID 更新，不删除源文件中已消失的旧实例。多个源对象不能更新同一目标。所有 Tiled 对象 ID 全局校验，目标地图中其他实例保留。

调用方必须传入实际共享表单、模板/单位解析器，以及与加载描述一致的显式 PixelTransform。导入复用 pixelToWorld，累加分组/图层 offsetx/y，并绕对象原点应用旋转；不从 tilewidth 猜世界单位。支持点、圆形 ellipse、矩形和简单多边形。非圆 ellipse、tile/text/polyline/capsule/template 对象及选中图层的非零 tile offset/非单位 parallax 明确拒绝。普通非生成对象的几何与自定义属性忽略；选中几何、图层的未知字段和未知 eve.spawn 保留属性拒绝。

准备阶段完整 canonical 编译候选，不修改文档和历史；commit 检查原表单身份、源修订和 preimage，通过同一 `$source` 属性事务发布，因此可使用既有 undo/redo、保存和运行 JSON 导出。过期、被消费或已销毁表单的计划拒绝。后端失败的待提交操作继续由表单 retry/discard 管理。导入不写 Tiled 文件、不启动运行世界，也不建立第二套历史。

已知 JSON 格式版本为 1.0–1.12（旧数字编码仅 1.0–1.5）；结构上限为嵌套 32、图层 4096、源对象/几何点各 65536、选中对象 1024、单多边形顶点 1024。一般旋转使用导入平台 double/libm 舍入，不承诺跨导入平台逐位一致；运行资产保存最终 World2D 数值，运行时和撤销不会重新求旋转。


正式 RPG 生成编辑器的会话面板现有 Tiled geometry import 页。先停止独立运行预览，填写来源路径、登记的稳定来源 UUID；新对象还须填写要继承配置的已有实例 ID，引用已有实例时可留空。Prepare 只显示琥珀色候选，Commit 使用现有撤销事务，Cancel 不改源。错误保留候选供检查；正常关闭和重新启动运行预览前须先提交或取消。Save 和 Export 仍由原面板执行。示例操作见 examples/spawn-editor/README.md。


### 无编辑器的地图生成运行组合

`spawn-map-rpg-runtime` 和 `spawn-map-rts-runtime` 分别保留 RPG / RTS 地图生成组合，排除 authoring 卫星及另一领域。地图依旧包含图形与窗口依赖，运行正式示例需要可用的图形环境；它们不是 headless profile。显式开启编辑卫星或禁用所需组合根会在配置阶段失败。

沿用根 Makefile 的 profile 入口，例如：

```sh
make profile/configure PROFILE=spawn-map-rpg-runtime
make profile/build PROFILE=spawn-map-rpg-runtime
make profile/smoke PROFILE=spawn-map-rpg-runtime
```

RTS 将 profile 替换为 `spawn-map-rts-runtime`。smoke 会执行 provider present/absent、所需核心/地图/领域契约，以及正式营地和三波或增援示例；RTS 的逐分配点恢复测试耗时较长，不应省略。构建依赖、宿主平台和 generator 参数沿用标准 profile 入口。

对于已构建的 native OBJECT 产物，可额外运行实际链接审计：

```sh
python3 scripts/profile_matrix.py --profile spawn-map-rpg-runtime --audit-link
```

如配置使用了自定义目录，同步传入 `--build-root`。证据保存在该 profile 的 `profile/map_spawn/boundary/`，包括实际模块输入、实现符号、动态依赖及二进制摘要。审计器目前接纳 Darwin/Linux OBJECT；macOS 已有本机验证，Linux 和其他链接模式不能仅据此宣称通过。SDK 安装仍沿用标准 `cmake --install`，先完成标准依赖构建；平台验收范围见设计文档 §12。
### 异步寻路

`pf.findPathAsync(sx, sy, gx, gy)` 和 `pf.findGroupPathAsync(sx, sy, gx, gy)` 完成后提供独立的 Path，不可达时长度为零。`pf.buildFlowFieldAsync(gx, gy)` 提供 FlowField，可以在同一版本的网格上交给 `followFlow`。提交和领取均按[异步任务契约](thread.md)检查 Result。

提交在地图所属线程捕获整个网格，工作线程使用独立数据计算。地形变化不会更新已提交的路径，调用方应丢弃过期结果。多个单位前往同一目标时，建议只构建一次流场。
