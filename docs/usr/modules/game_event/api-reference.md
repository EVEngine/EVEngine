# game_event：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## GameEventLog

- `querySequence(sequence: int)` → `dynamic`；[绑定实现 L773](../../../../src/modules/game_event/GameEvent.cpp#L773)。
- `querySource(source: string)` → `int`；[绑定实现 L771](../../../../src/modules/game_event/GameEvent.cpp#L771)。
- `querySubject(subject: string)` → `int`；[绑定实现 L772](../../../../src/modules/game_event/GameEvent.cpp#L772)。
- `reset()` → `void`；[绑定实现 L789](../../../../src/modules/game_event/GameEvent.cpp#L789)。

## GameEventRecord

- `getCausation()` → `dynamic`；[绑定实现 L683](../../../../src/modules/game_event/GameEvent.cpp#L683)。
- `getCausationKind()` → `dynamic`；[绑定实现 L684](../../../../src/modules/game_event/GameEvent.cpp#L684)。
- `getCorrelation()` → `dynamic`；[绑定实现 L687](../../../../src/modules/game_event/GameEvent.cpp#L687)。
- `getCorrelationKind()` → `dynamic`；[绑定实现 L688](../../../../src/modules/game_event/GameEvent.cpp#L688)。
- `getEventId()` → `dynamic`；[绑定实现 L677](../../../../src/modules/game_event/GameEvent.cpp#L677)。
- `getFlags()` → `dynamic`；[绑定实现 L695](../../../../src/modules/game_event/GameEvent.cpp#L695)。
- `getPayload()` → `dynamic`；[绑定实现 L696](../../../../src/modules/game_event/GameEvent.cpp#L696)。
- `getSchemaId()` → `dynamic`；[绑定实现 L691](../../../../src/modules/game_event/GameEvent.cpp#L691)。
- `getSchemaVersion()` → `dynamic`；[绑定实现 L692](../../../../src/modules/game_event/GameEvent.cpp#L692)。
- `getSequence()` → `dynamic`；[绑定实现 L678](../../../../src/modules/game_event/GameEvent.cpp#L678)。
- `getSource()` → `dynamic`；[绑定实现 L681](../../../../src/modules/game_event/GameEvent.cpp#L681)。

## 接收者见绑定源码

- `getName()` → `string`；[绑定实现 L804](../../../../src/modules/game_event/GameEvent.cpp#L804)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
