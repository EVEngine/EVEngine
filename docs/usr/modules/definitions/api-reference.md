# definitions：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## Definition

- `getGeneration()` → `dynamic`；[绑定实现 L678](../../../../src/modules/definitions/Definitions.cpp#L678)。
- `getId()` → `dynamic`；[绑定实现 L674](../../../../src/modules/definitions/Definitions.cpp#L674)。
- `getType()` → `dynamic`；[绑定实现 L673](../../../../src/modules/definitions/Definitions.cpp#L673)。
- `getVersion()` → `dynamic`；[绑定实现 L675](../../../../src/modules/definitions/Definitions.cpp#L675)。

## DefinitionEvent

- `getGeneration()` → `dynamic`；[绑定实现 L697](../../../../src/modules/definitions/Definitions.cpp#L697)。
- `getId()` → `dynamic`；[绑定实现 L693](../../../../src/modules/definitions/Definitions.cpp#L693)。
- `getName()` → `dynamic`；[绑定实现 L691](../../../../src/modules/definitions/Definitions.cpp#L691)。
- `getSequence()` → `dynamic`；[绑定实现 L688](../../../../src/modules/definitions/Definitions.cpp#L688)。
- `getType()` → `dynamic`；[绑定实现 L692](../../../../src/modules/definitions/Definitions.cpp#L692)。
- `getVersion()` → `dynamic`；[绑定实现 L694](../../../../src/modules/definitions/Definitions.cpp#L694)。

## DefinitionRegistry

- `clearEvents()` → `void`；[绑定实现 L796](../../../../src/modules/definitions/Definitions.cpp#L796)。
- `eventCount()` → `int`；[绑定实现 L792](../../../../src/modules/definitions/Definitions.cpp#L792)。
- `generationOf(type: string, id: string)` → `dynamic`；[绑定实现 L817](../../../../src/modules/definitions/Definitions.cpp#L817)。
- `handle(type: string, id: string)` → `dynamic`；[绑定实现 L806](../../../../src/modules/definitions/Definitions.cpp#L806)。
- `size()` → `int`；[绑定实现 L784](../../../../src/modules/definitions/Definitions.cpp#L784)。

## 接收者见绑定源码

- `getName()` → `string`；[绑定实现 L835](../../../../src/modules/definitions/Definitions.cpp#L835)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
