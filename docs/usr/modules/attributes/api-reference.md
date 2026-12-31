# attributes：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## AttributeSet

- `clearModifiers()` → `void`；[绑定实现 L74](../../../../src/modules/attributes/Attributes.cpp#L74)。
- `getModifierAttribute(index: int)` → `string`；[绑定实现 L80](../../../../src/modules/attributes/Attributes.cpp#L80)。
- `getModifierCount()` → `int`；[绑定实现 L75](../../../../src/modules/attributes/Attributes.cpp#L75)。
- `getModifierOperation(index: int)` → `string`；[绑定实现 L88](../../../../src/modules/attributes/Attributes.cpp#L88)。
- `getModifierPriority(index: int)` → `int`；[绑定实现 L94](../../../../src/modules/attributes/Attributes.cpp#L94)。
- `getModifierSequence(index: int)` → `int`；[绑定实现 L98](../../../../src/modules/attributes/Attributes.cpp#L98)。
- `getModifierSource(index: int)` → `string`；[绑定实现 L84](../../../../src/modules/attributes/Attributes.cpp#L84)。
- `getSubject()` → `string`；[绑定实现 L45](../../../../src/modules/attributes/Attributes.cpp#L45)。
- `has(key: string)` → `bool`；[绑定实现 L53](../../../../src/modules/attributes/Attributes.cpp#L53)。
- `modifyBase(key: string, value: float)` → `void`；[绑定实现 L49](../../../../src/modules/attributes/Attributes.cpp#L49)。

## 接收者见绑定源码

- `getName()` → `string`；[绑定实现 L107](../../../../src/modules/attributes/Attributes.cpp#L107)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
