# definitions：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## Definition

- `getGeneration()` → `dynamic`；[绑定实现 L723](../../../../src/modules/definitions/Definitions.cpp#L723)。
- `getId()` → `dynamic`；[绑定实现 L719](../../../../src/modules/definitions/Definitions.cpp#L719)。
- `getType()` → `dynamic`；[绑定实现 L718](../../../../src/modules/definitions/Definitions.cpp#L718)。
- `getVersion()` → `dynamic`；[绑定实现 L720](../../../../src/modules/definitions/Definitions.cpp#L720)。

## DefinitionEvent

- `getGeneration()` → `dynamic`；[绑定实现 L739](../../../../src/modules/definitions/Definitions.cpp#L739)。
- `getId()` → `dynamic`；[绑定实现 L735](../../../../src/modules/definitions/Definitions.cpp#L735)。
- `getName()` → `dynamic`；[绑定实现 L733](../../../../src/modules/definitions/Definitions.cpp#L733)。
- `getSequence()` → `dynamic`；[绑定实现 L730](../../../../src/modules/definitions/Definitions.cpp#L730)。
- `getType()` → `dynamic`；[绑定实现 L734](../../../../src/modules/definitions/Definitions.cpp#L734)。
- `getVersion()` → `dynamic`；[绑定实现 L736](../../../../src/modules/definitions/Definitions.cpp#L736)。

## DefinitionRegistry

- `clearEvents()` → `void`；[绑定实现 L836](../../../../src/modules/definitions/Definitions.cpp#L836)。
- `eventCount()` → `int`；[绑定实现 L832](../../../../src/modules/definitions/Definitions.cpp#L832)。
- `generationOf(type: string, id: string)` → `dynamic`；[绑定实现 L857](../../../../src/modules/definitions/Definitions.cpp#L857)。
- `handle(type: string, id: string)` → `dynamic`；[绑定实现 L846](../../../../src/modules/definitions/Definitions.cpp#L846)。
- `remove(type: string, id: string)` → `dynamic`；[绑定实现 L770](../../../../src/modules/definitions/Definitions.cpp#L770)。
- `size()` → `int`；[绑定实现 L824](../../../../src/modules/definitions/Definitions.cpp#L824)。

## 接收者见绑定源码

- `getName()` → `string`；[绑定实现 L875](../../../../src/modules/definitions/Definitions.cpp#L875)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
