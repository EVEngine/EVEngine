# weather：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## 接收者见绑定源码

- `getFogColorB()` → `float`；[绑定实现 L702](../../../../src/modules/weather/Weather.cpp#L702)。
- `getFogColorG()` → `float`；[绑定实现 L701](../../../../src/modules/weather/Weather.cpp#L701)。
- `getFogColorR()` → `float`；[绑定实现 L700](../../../../src/modules/weather/Weather.cpp#L700)。
- `getFogDensity()` → `float`；[绑定实现 L704](../../../../src/modules/weather/Weather.cpp#L704)。
- `getName()` → `string`；[绑定实现 L648](../../../../src/modules/weather/Weather.cpp#L648)。
- `getPreset()` → `string`；[绑定实现 L652](../../../../src/modules/weather/Weather.cpp#L652)。
- `getSkyColorB()` → `float`；[绑定实现 L696](../../../../src/modules/weather/Weather.cpp#L696)。
- `getSkyColorG()` → `float`；[绑定实现 L695](../../../../src/modules/weather/Weather.cpp#L695)。
- `getSkyColorR()` → `float`；[绑定实现 L694](../../../../src/modules/weather/Weather.cpp#L694)。
- `getSunIntensity()` → `float`；[绑定实现 L698](../../../../src/modules/weather/Weather.cpp#L698)。
- `getWindDirection()` → `float`；[绑定实现 L658](../../../../src/modules/weather/Weather.cpp#L658)。
- `init(gfx: Graphics)` → `void`；[绑定实现 L649](../../../../src/modules/weather/Weather.cpp#L649)。
- `isLightningEnabled()` → `bool`；[绑定实现 L690](../../../../src/modules/weather/Weather.cpp#L690)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
