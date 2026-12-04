# map：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## Fov

- `getBlockEmpty()` → `bool`；[绑定实现 L551](../../../../src/modules/map/Map.cpp#L551)。
- `getCliffBlock()` → `float`；[绑定实现 L560](../../../../src/modules/map/Map.cpp#L560)。
- `getCornerPeek()` → `bool`；[绑定实现 L546](../../../../src/modules/map/Map.cpp#L546)。
- `getDetectionMargin()` → `float`；[绑定实现 L581](../../../../src/modules/map/Map.cpp#L581)。
- `getEyeOffset()` → `float`；[绑定实现 L562](../../../../src/modules/map/Map.cpp#L562)。
- `getPerceptionRadiusScale()` → `float`；[绑定实现 L579](../../../../src/modules/map/Map.cpp#L579)。
- `getVerticalRange()` → `int`；[绑定实现 L564](../../../../src/modules/map/Map.cpp#L564)。

## Pathfinder

- `getBlockEmpty()` → `bool`；[绑定实现 L495](../../../../src/modules/map/Map.cpp#L495)。
- `getDiagonal()` → `bool`；[绑定实现 L490](../../../../src/modules/map/Map.cpp#L490)。

## TileLayer

- `depthYAt(tx: int, ty: int)` → `float`；[绑定实现 L463](../../../../src/modules/map/Map.cpp#L463)。
- `getAutoReload()` → `bool`；[绑定实现 L459](../../../../src/modules/map/Map.cpp#L459)。
- `getConfigPath()` → `string`；[绑定实现 L460](../../../../src/modules/map/Map.cpp#L460)。
- `getMapHeight()` → `int`；[绑定实现 L393](../../../../src/modules/map/Map.cpp#L393)。
- `getMapWidth()` → `int`；[绑定实现 L392](../../../../src/modules/map/Map.cpp#L392)。

## 接收者见绑定源码

- `getLayerCount()` → `int`；[绑定实现 L641](../../../../src/modules/map/Map.cpp#L641)。
- `getName()` → `string`；[绑定实现 L606](../../../../src/modules/map/Map.cpp#L606)。
- `getObjectCount()` → `int`；[绑定实现 L643](../../../../src/modules/map/Map.cpp#L643)。
- `getObjectGid(i: int)` → `int`；[绑定实现 L650](../../../../src/modules/map/Map.cpp#L650)。
- `getObjectHeight(i: int)` → `float`；[绑定实现 L649](../../../../src/modules/map/Map.cpp#L649)。
- `getObjectName(i: int)` → `string`；[绑定实现 L644](../../../../src/modules/map/Map.cpp#L644)。
- `getObjectType(i: int)` → `string`；[绑定实现 L645](../../../../src/modules/map/Map.cpp#L645)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
