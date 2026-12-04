# card：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## CardData

- `getTintB()` → `float`；[绑定实现 L900](../../../../src/modules/card/Card.cpp#L900)。
- `getTintG()` → `float`；[绑定实现 L899](../../../../src/modules/card/Card.cpp#L899)。

## CardPlaneMapper

- `getBasisNX()` → `float`；[绑定实现 L819](../../../../src/modules/card/Card.cpp#L819)。
- `getBasisNY()` → `float`；[绑定实现 L820](../../../../src/modules/card/Card.cpp#L820)。
- `getBasisNZ()` → `float`；[绑定实现 L821](../../../../src/modules/card/Card.cpp#L821)。
- `getBasisUX()` → `float`；[绑定实现 L813](../../../../src/modules/card/Card.cpp#L813)。
- `getBasisUY()` → `float`；[绑定实现 L814](../../../../src/modules/card/Card.cpp#L814)。
- `getBasisUZ()` → `float`；[绑定实现 L815](../../../../src/modules/card/Card.cpp#L815)。
- `getBasisVX()` → `float`；[绑定实现 L816](../../../../src/modules/card/Card.cpp#L816)。
- `getBasisVY()` → `float`；[绑定实现 L817](../../../../src/modules/card/Card.cpp#L817)。
- `getBasisVZ()` → `float`；[绑定实现 L818](../../../../src/modules/card/Card.cpp#L818)。

## LayoutConfig

- `getArcHeight()` → `float`；[绑定实现 L757](../../../../src/modules/card/Card.cpp#L757)。
- `getCardH()` → `float`；[绑定实现 L749](../../../../src/modules/card/Card.cpp#L749)。
- `getCardW()` → `float`；[绑定实现 L747](../../../../src/modules/card/Card.cpp#L747)。
- `getDeckX()` → `float`；[绑定实现 L787](../../../../src/modules/card/Card.cpp#L787)。
- `getDeckY()` → `float`；[绑定实现 L789](../../../../src/modules/card/Card.cpp#L789)。
- `getDisabledAlpha()` → `float`；[绑定实现 L783](../../../../src/modules/card/Card.cpp#L783)。
- `getDragThreshold()` → `float`；[绑定实现 L791](../../../../src/modules/card/Card.cpp#L791)。
- `getFlipSpeed()` → `float`；[绑定实现 L771](../../../../src/modules/card/Card.cpp#L771)。
- `getHandX()` → `float`；[绑定实现 L753](../../../../src/modules/card/Card.cpp#L753)。
- `getHandY()` → `float`；[绑定实现 L755](../../../../src/modules/card/Card.cpp#L755)。
- `getHoverLift()` → `float`；[绑定实现 L765](../../../../src/modules/card/Card.cpp#L765)。
- `getHoverRotation()` → `bool`；[绑定实现 L761](../../../../src/modules/card/Card.cpp#L761)。
- `getHoverScale()` → `float`；[绑定实现 L763](../../../../src/modules/card/Card.cpp#L763)。
- `getHoverSpeed()` → `float`；[绑定实现 L767](../../../../src/modules/card/Card.cpp#L767)。
- `getMotionSpeed()` → `float`；[绑定实现 L769](../../../../src/modules/card/Card.cpp#L769)。
- `getRotationAngle()` → `float`；[绑定实现 L759](../../../../src/modules/card/Card.cpp#L759)。
- `getShowZones()` → `bool`；[绑定实现 L785](../../../../src/modules/card/Card.cpp#L785)。
- `getSpacing()` → `float`；[绑定实现 L751](../../../../src/modules/card/Card.cpp#L751)。

## Zone

- `getColorB()` → `float`；[绑定实现 L950](../../../../src/modules/card/Card.cpp#L950)。
- `getColorG()` → `float`；[绑定实现 L949](../../../../src/modules/card/Card.cpp#L949)。

## 接收者见绑定源码

- `getCardDefinitionAttack(id: string)` → `int`；[绑定实现 L1028](../../../../src/modules/card/Card.cpp#L1028)。
- `getCardDefinitionCost(id: string)` → `int`；[绑定实现 L1027](../../../../src/modules/card/Card.cpp#L1027)。
- `getCardDefinitionHealth(id: string)` → `int`；[绑定实现 L1029](../../../../src/modules/card/Card.cpp#L1029)。
- `getCardDefinitionKind(id: string)` → `string`；[绑定实现 L1026](../../../../src/modules/card/Card.cpp#L1026)。
- `getCardDefinitionTintB(id: string)` → `float`；[绑定实现 L1032](../../../../src/modules/card/Card.cpp#L1032)。
- `getCardDefinitionTintG(id: string)` → `float`；[绑定实现 L1031](../../../../src/modules/card/Card.cpp#L1031)。
- `getCardDefinitionTintR(id: string)` → `float`；[绑定实现 L1030](../../../../src/modules/card/Card.cpp#L1030)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
