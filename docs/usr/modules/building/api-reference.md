# building：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## Ghost

- `getBuildingId()` → `string`；[绑定实现 L325](../../../../src/modules/building/Building.cpp#L325)。
- `getCellX()` → `int`；[绑定实现 L327](../../../../src/modules/building/Building.cpp#L327)。
- `getCellY()` → `int`；[绑定实现 L328](../../../../src/modules/building/Building.cpp#L328)。
- `getElevation()` → `float`；[绑定实现 L333](../../../../src/modules/building/Building.cpp#L333)。
- `getRotationDeg()` → `float`；[绑定实现 L335](../../../../src/modules/building/Building.cpp#L335)。
- `getWorldX()` → `float`；[绑定实现 L330](../../../../src/modules/building/Building.cpp#L330)。
- `getWorldY()` → `float`；[绑定实现 L331](../../../../src/modules/building/Building.cpp#L331)。
- `setElevation(elevation: float)` → `void`；[绑定实现 L334](../../../../src/modules/building/Building.cpp#L334)。
- `setWorld(worldX: float, worldY: float)` → `void`；[绑定实现 L332](../../../../src/modules/building/Building.cpp#L332)。

## PlacementSession

- `getBuildingId()` → `string`；[绑定实现 L368](../../../../src/modules/building/Building.cpp#L368)。
- `getGhost()` → `Ghost`；[绑定实现 L369](../../../../src/modules/building/Building.cpp#L369)。
- `getMode()` → `string`；[绑定实现 L371](../../../../src/modules/building/Building.cpp#L371)。
- `getRotationDeg()` → `float`；[绑定实现 L374](../../../../src/modules/building/Building.cpp#L374)。
- `stopPlacement()` → `void`；[绑定实现 L366](../../../../src/modules/building/Building.cpp#L366)。

## PlacementWorld

- `cellToWorld3DX(cellX: int, cellY: int, elevation: float)` → `float`；[绑定实现 L245](../../../../src/modules/building/Building.cpp#L245)。
- `cellToWorld3DY(cellX: int, cellY: int, elevation: float)` → `float`；[绑定实现 L246](../../../../src/modules/building/Building.cpp#L246)。
- `cellToWorld3DZ(cellX: int, cellY: int, elevation: float)` → `float`；[绑定实现 L247](../../../../src/modules/building/Building.cpp#L247)。
- `cellToWorldX(cellX: int)` → `float`；[绑定实现 L243](../../../../src/modules/building/Building.cpp#L243)。
- `cellToWorldY(cellY: int)` → `float`；[绑定实现 L244](../../../../src/modules/building/Building.cpp#L244)。
- `clearTerrainGidMap()` → `void`；[绑定实现 L259](../../../../src/modules/building/Building.cpp#L259)。
- `clearTileLayer()` → `void`；[绑定实现 L256](../../../../src/modules/building/Building.cpp#L256)。
- `getBuildingCellX(instanceId: int)` → `int`；[绑定实现 L275](../../../../src/modules/building/Building.cpp#L275)。
- `getBuildingCellY(instanceId: int)` → `int`；[绑定实现 L276](../../../../src/modules/building/Building.cpp#L276)。
- `getBuildingChannel(instanceId: int)` → `string`；[绑定实现 L290](../../../../src/modules/building/Building.cpp#L290)。
- `getBuildingCount()` → `int`；[绑定实现 L272](../../../../src/modules/building/Building.cpp#L272)。
- `getBuildingElevation(instanceId: int)` → `float`；[绑定实现 L280](../../../../src/modules/building/Building.cpp#L280)。
- `getBuildingId(instanceId: int)` → `string`；[绑定实现 L274](../../../../src/modules/building/Building.cpp#L274)。
- `getBuildingInstanceAt(index: int)` → `int`；[绑定实现 L295](../../../../src/modules/building/Building.cpp#L295)。
- `getBuildingProp(instanceId: int, key: string, fallback: string)` → `string`；[绑定实现 L292](../../../../src/modules/building/Building.cpp#L292)。
- `getBuildingRotation(instanceId: int)` → `float`；[绑定实现 L291](../../../../src/modules/building/Building.cpp#L291)。
- `getBuildingWorldX(instanceId: int)` → `float`；[绑定实现 L277](../../../../src/modules/building/Building.cpp#L277)。
- `getBuildingWorldY(instanceId: int)` → `float`；[绑定实现 L278](../../../../src/modules/building/Building.cpp#L278)。
- `getBuildingWorldZ(instanceId: int)` → `float`；[绑定实现 L279](../../../../src/modules/building/Building.cpp#L279)。
- `getCellSize()` → `float`；[绑定实现 L217](../../../../src/modules/building/Building.cpp#L217)。
- `getExtra(key: string, fallback: string)` → `string`；[绑定实现 L240](../../../../src/modules/building/Building.cpp#L240)。
- `getGridLayoutName()` → `string`；[绑定实现 L231](../../../../src/modules/building/Building.cpp#L231)。
- `getGridPlaneName()` → `string`；[绑定实现 L233](../../../../src/modules/building/Building.cpp#L233)。
- `getOriginX()` → `float`；[绑定实现 L219](../../../../src/modules/building/Building.cpp#L219)。
- `getOriginY()` → `float`；[绑定实现 L220](../../../../src/modules/building/Building.cpp#L220)。
- `getSnapMode()` → `string`；[绑定实现 L226](../../../../src/modules/building/Building.cpp#L226)。
- `getTileLayer()` → `TileLayer`；[绑定实现 L255](../../../../src/modules/building/Building.cpp#L255)。
- `getValidateRule()` → `string`；[绑定实现 L228](../../../../src/modules/building/Building.cpp#L228)。
- `hasGridFromLayer()` → `bool`；[绑定实现 L238](../../../../src/modules/building/Building.cpp#L238)。
- `inBounds(cellX: int, cellY: int)` → `bool`；[绑定实现 L253](../../../../src/modules/building/Building.cpp#L253)。
- `setBuildingProp(instanceId: int, key: string, value: string)` → `void`；[绑定实现 L293](../../../../src/modules/building/Building.cpp#L293)。
- `setExtra(key: string, value: string)` → `void`；[绑定实现 L239](../../../../src/modules/building/Building.cpp#L239)。
- `setGridFromLayer(layer: TileLayer)` → `void`；[绑定实现 L237](../../../../src/modules/building/Building.cpp#L237)。
- `setSnapMode(mode: string)` → `void`；[绑定实现 L227](../../../../src/modules/building/Building.cpp#L227)。
- `setValidateRule(rule: string)` → `void`；[绑定实现 L229](../../../../src/modules/building/Building.cpp#L229)。
- `worldToCell3DX(worldX: float, worldY: float, worldZ: float)` → `int`；[绑定实现 L248](../../../../src/modules/building/Building.cpp#L248)。
- `worldToCell3DY(worldX: float, worldY: float, worldZ: float)` → `int`；[绑定实现 L249](../../../../src/modules/building/Building.cpp#L249)。
- `worldToCellX(worldX: float)` → `int`；[绑定实现 L241](../../../../src/modules/building/Building.cpp#L241)。
- `worldToCellY(worldY: float)` → `int`；[绑定实现 L242](../../../../src/modules/building/Building.cpp#L242)。

## 接收者见绑定源码

- `getBuildingCategory(buildingId: string)` → `string`；[绑定实现 L431](../../../../src/modules/building/Building.cpp#L431)。
- `getBuildingChannel(buildingId: string)` → `string`；[绑定实现 L437](../../../../src/modules/building/Building.cpp#L437)。
- `getBuildingFootprintH(buildingId: string)` → `int`；[绑定实现 L433](../../../../src/modules/building/Building.cpp#L433)。
- `getBuildingFootprintW(buildingId: string)` → `int`；[绑定实现 L432](../../../../src/modules/building/Building.cpp#L432)。
- `getBuildingRenderMode(buildingId: string)` → `string`；[绑定实现 L438](../../../../src/modules/building/Building.cpp#L438)。
- `getBuildingRotationMode(buildingId: string)` → `string`；[绑定实现 L435](../../../../src/modules/building/Building.cpp#L435)。
- `getBuildingValidateRule(buildingId: string)` → `string`；[绑定实现 L436](../../../../src/modules/building/Building.cpp#L436)。
- `getBuildingVisual2d(buildingId: string, key: string, fallback: string)` → `string`；[绑定实现 L441](../../../../src/modules/building/Building.cpp#L441)。
- `getBuildingVisual3d(buildingId: string, key: string, fallback: string)` → `string`；[绑定实现 L442](../../../../src/modules/building/Building.cpp#L442)。
- `getChangeEventAction(index: int)` → `string`；[绑定实现 L458](../../../../src/modules/building/Building.cpp#L458)。
- `getChangeEventBuildingId(index: int)` → `string`；[绑定实现 L460](../../../../src/modules/building/Building.cpp#L460)。
- `getChangeEventCellX(index: int)` → `int`；[绑定实现 L462](../../../../src/modules/building/Building.cpp#L462)。
- `getChangeEventCellY(index: int)` → `int`；[绑定实现 L463](../../../../src/modules/building/Building.cpp#L463)。
- `getChangeEventCount()` → `int`；[绑定实现 L457](../../../../src/modules/building/Building.cpp#L457)。
- `getChangeEventInstanceId(index: int)` → `int`；[绑定实现 L461](../../../../src/modules/building/Building.cpp#L461)。
- `getChangeEventOtherCellX(index: int)` → `int`；[绑定实现 L464](../../../../src/modules/building/Building.cpp#L464)。
- `getChangeEventOtherCellY(index: int)` → `int`；[绑定实现 L465](../../../../src/modules/building/Building.cpp#L465)。
- `getChangeEventRotation(index: int)` → `float`；[绑定实现 L466](../../../../src/modules/building/Building.cpp#L466)。
- `getChangeEventWorldId(index: int)` → `string`；[绑定实现 L459](../../../../src/modules/building/Building.cpp#L459)。
- `getPlaneSurfaceHeight()` → `float`；[绑定实现 L455](../../../../src/modules/building/Building.cpp#L455)。
- `getSurfaceCount()` → `int`；[绑定实现 L452](../../../../src/modules/building/Building.cpp#L452)。
- `getSurfaceName(index: int)` → `string`；[绑定实现 L453](../../../../src/modules/building/Building.cpp#L453)。
- `hasSurface(name: string)` → `bool`；[绑定实现 L451](../../../../src/modules/building/Building.cpp#L451)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
