# definitions：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## Definition

- `getGeneration()` → `dynamic`；[绑定实现 L760](../../../../src/modules/definitions/Definitions.cpp#L760)。
- `getId()` → `dynamic`；[绑定实现 L756](../../../../src/modules/definitions/Definitions.cpp#L756)。
- `getType()` → `dynamic`；[绑定实现 L755](../../../../src/modules/definitions/Definitions.cpp#L755)。
- `getVersion()` → `dynamic`；[绑定实现 L757](../../../../src/modules/definitions/Definitions.cpp#L757)。

## DefinitionEvent

- `getGeneration()` → `dynamic`；[绑定实现 L779](../../../../src/modules/definitions/Definitions.cpp#L779)。
- `getId()` → `dynamic`；[绑定实现 L775](../../../../src/modules/definitions/Definitions.cpp#L775)。
- `getName()` → `dynamic`；[绑定实现 L773](../../../../src/modules/definitions/Definitions.cpp#L773)。
- `getSequence()` → `dynamic`；[绑定实现 L770](../../../../src/modules/definitions/Definitions.cpp#L770)。
- `getType()` → `dynamic`；[绑定实现 L774](../../../../src/modules/definitions/Definitions.cpp#L774)。
- `getVersion()` → `dynamic`；[绑定实现 L776](../../../../src/modules/definitions/Definitions.cpp#L776)。

## DefinitionRegistry

- `clearEvents()` → `void`；[绑定实现 L878](../../../../src/modules/definitions/Definitions.cpp#L878)。
- `eventCount()` → `int`；[绑定实现 L874](../../../../src/modules/definitions/Definitions.cpp#L874)。
- `generationOf(type: string, id: string)` → `dynamic`；[绑定实现 L899](../../../../src/modules/definitions/Definitions.cpp#L899)。
- `handle(type: string, id: string)` → `dynamic`；[绑定实现 L888](../../../../src/modules/definitions/Definitions.cpp#L888)。
- `size()` → `int`；[绑定实现 L866](../../../../src/modules/definitions/Definitions.cpp#L866)。

## 接收者见绑定源码

- `getName()` → `string`；[绑定实现 L917](../../../../src/modules/definitions/Definitions.cpp#L917)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
