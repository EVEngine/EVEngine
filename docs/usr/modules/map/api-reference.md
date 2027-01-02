# map：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## Fov

- `getBlockEmpty()` → `bool`；[绑定实现 L578](../../../../src/modules/map/Map.cpp#L578)。
- `getCliffBlock()` → `float`；[绑定实现 L587](../../../../src/modules/map/Map.cpp#L587)。
- `getCornerPeek()` → `bool`；[绑定实现 L573](../../../../src/modules/map/Map.cpp#L573)。
- `getDetectionMargin()` → `float`；[绑定实现 L608](../../../../src/modules/map/Map.cpp#L608)。
- `getEyeOffset()` → `float`；[绑定实现 L589](../../../../src/modules/map/Map.cpp#L589)。
- `getPerceptionRadiusScale()` → `float`；[绑定实现 L606](../../../../src/modules/map/Map.cpp#L606)。
- `getVerticalRange()` → `int`；[绑定实现 L591](../../../../src/modules/map/Map.cpp#L591)。

## Pathfinder

- `getBlockEmpty()` → `bool`；[绑定实现 L512](../../../../src/modules/map/Map.cpp#L512)。
- `getDiagonal()` → `bool`；[绑定实现 L507](../../../../src/modules/map/Map.cpp#L507)。

## TileLayer

- `depthYAt(tx: int, ty: int)` → `float`；[绑定实现 L478](../../../../src/modules/map/Map.cpp#L478)。
- `getAutoReload()` → `bool`；[绑定实现 L474](../../../../src/modules/map/Map.cpp#L474)。
- `getConfigPath()` → `string`；[绑定实现 L475](../../../../src/modules/map/Map.cpp#L475)。
- `getMapHeight()` → `int`；[绑定实现 L408](../../../../src/modules/map/Map.cpp#L408)。
- `getMapWidth()` → `int`；[绑定实现 L407](../../../../src/modules/map/Map.cpp#L407)。

## 接收者见绑定源码

- `getLayerCount()` → `int`；[绑定实现 L668](../../../../src/modules/map/Map.cpp#L668)。
- `getName()` → `string`；[绑定实现 L633](../../../../src/modules/map/Map.cpp#L633)。
- `getObjectCount()` → `int`；[绑定实现 L670](../../../../src/modules/map/Map.cpp#L670)。
- `getObjectGid(i: int)` → `int`；[绑定实现 L677](../../../../src/modules/map/Map.cpp#L677)。
- `getObjectHeight(i: int)` → `float`；[绑定实现 L676](../../../../src/modules/map/Map.cpp#L676)。
- `getObjectName(i: int)` → `string`；[绑定实现 L671](../../../../src/modules/map/Map.cpp#L671)。
- `getObjectType(i: int)` → `string`；[绑定实现 L672](../../../../src/modules/map/Map.cpp#L672)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
