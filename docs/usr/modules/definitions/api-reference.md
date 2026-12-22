# definitions：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## Definition

- `getGeneration()` → `dynamic`；[绑定实现 L758](../../../../src/modules/definitions/Definitions.cpp#L758)。
- `getId()` → `dynamic`；[绑定实现 L754](../../../../src/modules/definitions/Definitions.cpp#L754)。
- `getType()` → `dynamic`；[绑定实现 L753](../../../../src/modules/definitions/Definitions.cpp#L753)。
- `getVersion()` → `dynamic`；[绑定实现 L755](../../../../src/modules/definitions/Definitions.cpp#L755)。

## DefinitionEvent

- `getGeneration()` → `dynamic`；[绑定实现 L777](../../../../src/modules/definitions/Definitions.cpp#L777)。
- `getId()` → `dynamic`；[绑定实现 L773](../../../../src/modules/definitions/Definitions.cpp#L773)。
- `getName()` → `dynamic`；[绑定实现 L771](../../../../src/modules/definitions/Definitions.cpp#L771)。
- `getSequence()` → `dynamic`；[绑定实现 L768](../../../../src/modules/definitions/Definitions.cpp#L768)。
- `getType()` → `dynamic`；[绑定实现 L772](../../../../src/modules/definitions/Definitions.cpp#L772)。
- `getVersion()` → `dynamic`；[绑定实现 L774](../../../../src/modules/definitions/Definitions.cpp#L774)。

## DefinitionRegistry

- `clearEvents()` → `void`；[绑定实现 L876](../../../../src/modules/definitions/Definitions.cpp#L876)。
- `eventCount()` → `int`；[绑定实现 L872](../../../../src/modules/definitions/Definitions.cpp#L872)。
- `generationOf(type: string, id: string)` → `dynamic`；[绑定实现 L897](../../../../src/modules/definitions/Definitions.cpp#L897)。
- `handle(type: string, id: string)` → `dynamic`；[绑定实现 L886](../../../../src/modules/definitions/Definitions.cpp#L886)。
- `size()` → `int`；[绑定实现 L864](../../../../src/modules/definitions/Definitions.cpp#L864)。

## 接收者见绑定源码

- `getName()` → `string`；[绑定实现 L915](../../../../src/modules/definitions/Definitions.cpp#L915)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
