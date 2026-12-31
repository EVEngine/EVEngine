# spritestack：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## SpriteStack2D

- `getOutlineWidth()` → `float`；[绑定实现 L245](../../../../src/modules/spritestack/SpriteStack2D.cpp#L245)。
- `getShadowEnabled()` → `bool`；[绑定实现 L241](../../../../src/modules/spritestack/SpriteStack2D.cpp#L241)。
- `getVisible()` → `bool`；[绑定实现 L239](../../../../src/modules/spritestack/SpriteStack2D.cpp#L239)。
- `setOutlineColor(r: float, g: float, b: float)` → `void`；[绑定实现 L246](../../../../src/modules/spritestack/SpriteStack2D.cpp#L246)。

## SpriteStackBatch

- `getStackCount()` → `int`；[绑定实现 L255](../../../../src/modules/spritestack/SpriteStack2D.cpp#L255)。

## 接收者见绑定源码

- `getName()` → `string`；[绑定实现 L261](../../../../src/modules/spritestack/SpriteStack2D.cpp#L261)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
