# i18n：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## 接收者见绑定源码

- `clear()` → `void`；[绑定实现 L768](../../../../src/modules/i18n/I18n.cpp#L768)。
- `getDefaultLanguage()` → `string`；[绑定实现 L779](../../../../src/modules/i18n/I18n.cpp#L779)。
- `getLanguage()` → `string`；[绑定实现 L777](../../../../src/modules/i18n/I18n.cpp#L777)。
- `getLanguageAt(index: int)` → `string`；[绑定实现 L781](../../../../src/modules/i18n/I18n.cpp#L781)。
- `getLanguageCount()` → `int`；[绑定实现 L780](../../../../src/modules/i18n/I18n.cpp#L780)。
- `getName()` → `string`；[绑定实现 L738](../../../../src/modules/i18n/I18n.cpp#L738)。
- `selectLanguage(lang: string)` → `dynamic`；[绑定实现 L770](../../../../src/modules/i18n/I18n.cpp#L770)。
- `unload(lang: string)` → `void`；[绑定实现 L767](../../../../src/modules/i18n/I18n.cpp#L767)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
