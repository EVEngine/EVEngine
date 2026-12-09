# game_event：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## GameEventLog

- `querySequence(sequence: int)` → `dynamic`；[绑定实现 L684](../../../../src/modules/game_event/GameEvent.cpp#L684)。
- `querySource(source: string)` → `int`；[绑定实现 L682](../../../../src/modules/game_event/GameEvent.cpp#L682)。
- `querySubject(subject: string)` → `int`；[绑定实现 L683](../../../../src/modules/game_event/GameEvent.cpp#L683)。
- `reset()` → `void`；[绑定实现 L701](../../../../src/modules/game_event/GameEvent.cpp#L701)。

## GameEventRecord

- `getCausation()` → `dynamic`；[绑定实现 L594](../../../../src/modules/game_event/GameEvent.cpp#L594)。
- `getCausationKind()` → `dynamic`；[绑定实现 L595](../../../../src/modules/game_event/GameEvent.cpp#L595)。
- `getCorrelation()` → `dynamic`；[绑定实现 L598](../../../../src/modules/game_event/GameEvent.cpp#L598)。
- `getCorrelationKind()` → `dynamic`；[绑定实现 L599](../../../../src/modules/game_event/GameEvent.cpp#L599)。
- `getEventId()` → `dynamic`；[绑定实现 L588](../../../../src/modules/game_event/GameEvent.cpp#L588)。
- `getFlags()` → `dynamic`；[绑定实现 L606](../../../../src/modules/game_event/GameEvent.cpp#L606)。
- `getPayload()` → `dynamic`；[绑定实现 L607](../../../../src/modules/game_event/GameEvent.cpp#L607)。
- `getSchemaId()` → `dynamic`；[绑定实现 L602](../../../../src/modules/game_event/GameEvent.cpp#L602)。
- `getSchemaVersion()` → `dynamic`；[绑定实现 L603](../../../../src/modules/game_event/GameEvent.cpp#L603)。
- `getSequence()` → `dynamic`；[绑定实现 L589](../../../../src/modules/game_event/GameEvent.cpp#L589)。
- `getSource()` → `dynamic`；[绑定实现 L592](../../../../src/modules/game_event/GameEvent.cpp#L592)。

## 接收者见绑定源码

- `getName()` → `string`；[绑定实现 L716](../../../../src/modules/game_event/GameEvent.cpp#L716)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
