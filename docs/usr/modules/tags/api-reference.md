# tags：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## 接收者见绑定源码

- `capabilityAt(subject: string, index: int)` → `string`；[绑定实现 L132](../../../../src/modules/tags/Tags.cpp#L132)。
- `capabilityCount(subject: string)` → `int`；[绑定实现 L131](../../../../src/modules/tags/Tags.cpp#L131)。
- `count(subject: string)` → `int`；[绑定实现 L122](../../../../src/modules/tags/Tags.cpp#L122)。
- `eventAction(index: int)` → `string`；[绑定实现 L139](../../../../src/modules/tags/Tags.cpp#L139)。
- `eventSequence(index: int)` → `int`；[绑定实现 L138](../../../../src/modules/tags/Tags.cpp#L138)。
- `eventSubject(index: int)` → `string`；[绑定实现 L140](../../../../src/modules/tags/Tags.cpp#L140)。
- `eventValue(index: int)` → `string`；[绑定实现 L141](../../../../src/modules/tags/Tags.cpp#L141)。
- `getName()` → `string`；[绑定实现 L118](../../../../src/modules/tags/Tags.cpp#L118)。
- `removeCapability(subject: string, capability: string)` → `bool`；[绑定实现 L129](../../../../src/modules/tags/Tags.cpp#L129)。
- `requireAnyCapability(subject: string, requested: Array<dynamic>)` → `bool`；[绑定实现 L134](../../../../src/modules/tags/Tags.cpp#L134)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
