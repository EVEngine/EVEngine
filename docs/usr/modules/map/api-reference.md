# map：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## Fov

- `getBlockEmpty()` → `bool`；[绑定实现 L565](../../../../src/modules/map/Map.cpp#L565)。
- `getCliffBlock()` → `float`；[绑定实现 L574](../../../../src/modules/map/Map.cpp#L574)。
- `getCornerPeek()` → `bool`；[绑定实现 L560](../../../../src/modules/map/Map.cpp#L560)。
- `getDetectionMargin()` → `float`；[绑定实现 L595](../../../../src/modules/map/Map.cpp#L595)。
- `getEyeOffset()` → `float`；[绑定实现 L576](../../../../src/modules/map/Map.cpp#L576)。
- `getPerceptionRadiusScale()` → `float`；[绑定实现 L593](../../../../src/modules/map/Map.cpp#L593)。
- `getVerticalRange()` → `int`；[绑定实现 L578](../../../../src/modules/map/Map.cpp#L578)。

## Pathfinder

- `getBlockEmpty()` → `bool`；[绑定实现 L509](../../../../src/modules/map/Map.cpp#L509)。
- `getDiagonal()` → `bool`；[绑定实现 L504](../../../../src/modules/map/Map.cpp#L504)。

## TileLayer

- `depthYAt(tx: int, ty: int)` → `float`；[绑定实现 L477](../../../../src/modules/map/Map.cpp#L477)。
- `getAutoReload()` → `bool`；[绑定实现 L473](../../../../src/modules/map/Map.cpp#L473)。
- `getConfigPath()` → `string`；[绑定实现 L474](../../../../src/modules/map/Map.cpp#L474)。
- `getMapHeight()` → `int`；[绑定实现 L407](../../../../src/modules/map/Map.cpp#L407)。
- `getMapWidth()` → `int`；[绑定实现 L406](../../../../src/modules/map/Map.cpp#L406)。

## 接收者见绑定源码

- `getLayerCount()` → `int`；[绑定实现 L655](../../../../src/modules/map/Map.cpp#L655)。
- `getName()` → `string`；[绑定实现 L620](../../../../src/modules/map/Map.cpp#L620)。
- `getObjectCount()` → `int`；[绑定实现 L657](../../../../src/modules/map/Map.cpp#L657)。
- `getObjectGid(i: int)` → `int`；[绑定实现 L664](../../../../src/modules/map/Map.cpp#L664)。
- `getObjectHeight(i: int)` → `float`；[绑定实现 L663](../../../../src/modules/map/Map.cpp#L663)。
- `getObjectName(i: int)` → `string`；[绑定实现 L658](../../../../src/modules/map/Map.cpp#L658)。
- `getObjectType(i: int)` → `string`；[绑定实现 L659](../../../../src/modules/map/Map.cpp#L659)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
