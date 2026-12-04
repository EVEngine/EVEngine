# economy：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## Collector

- `destroy()` → `void`；[绑定实现 L210](../../../../src/modules/economy/Economy.cpp#L210)。
- `isIdle()` → `bool`；[绑定实现 L214](../../../../src/modules/economy/Economy.cpp#L214)。
- `totalGathered()` → `int`；[绑定实现 L219](../../../../src/modules/economy/Economy.cpp#L219)。

## GatherNode

- `amount()` → `int`；[绑定实现 L199](../../../../src/modules/economy/Economy.cpp#L199)。
- `depleted()` → `bool`；[绑定实现 L201](../../../../src/modules/economy/Economy.cpp#L201)。
- `destroy()` → `void`；[绑定实现 L197](../../../../src/modules/economy/Economy.cpp#L197)。
- `freeSlots()` → `int`；[绑定实现 L202](../../../../src/modules/economy/Economy.cpp#L202)。
- `regenTick()` → `void`；[绑定实现 L203](../../../../src/modules/economy/Economy.cpp#L203)。

## 接收者见绑定源码

- `clearGameplayControls()` → `void`；[绑定实现 L326](../../../../src/modules/economy/Economy.cpp#L326)。
- `clearMarkets()` → `dynamic`；[绑定实现 L270](../../../../src/modules/economy/Economy.cpp#L270)。
- `clearTypes()` → `dynamic`；[绑定实现 L247](../../../../src/modules/economy/Economy.cpp#L247)。
- `getCap(player: int, type: string)` → `int`；[绑定实现 L254](../../../../src/modules/economy/Economy.cpp#L254)。
- `getEventPlayer(index: int)` → `dynamic`；[绑定实现 L261](../../../../src/modules/economy/Economy.cpp#L261)。
- `getEventType(index: int)` → `dynamic`；[绑定实现 L262](../../../../src/modules/economy/Economy.cpp#L262)。
- `getGameplayControlCount()` → `int`；[绑定实现 L327](../../../../src/modules/economy/Economy.cpp#L327)。
- `getMarketCurrencyType(id: string)` → `dynamic`；[绑定实现 L277](../../../../src/modules/economy/Economy.cpp#L277)。
- `getMarketId(index: int)` → `dynamic`；[绑定实现 L273](../../../../src/modules/economy/Economy.cpp#L273)。
- `getMarketListingBasePrice(marketId: string, index: int)` → `dynamic`；[绑定实现 L289](../../../../src/modules/economy/Economy.cpp#L289)。
- `getMarketListingCount(marketId: string)` → `dynamic`；[绑定实现 L284](../../../../src/modules/economy/Economy.cpp#L284)。
- `getMarketListingResourceType(marketId: string, index: int)` → `dynamic`；[绑定实现 L286](../../../../src/modules/economy/Economy.cpp#L286)。
- `getMarketNationId(id: string)` → `dynamic`；[绑定实现 L276](../../../../src/modules/economy/Economy.cpp#L276)。
- `getMarketRegionId(id: string)` → `dynamic`；[绑定实现 L275](../../../../src/modules/economy/Economy.cpp#L275)。
- `getMarketScope(id: string)` → `dynamic`；[绑定实现 L274](../../../../src/modules/economy/Economy.cpp#L274)。
- `getMarketTariffBps(id: string)` → `dynamic`；[绑定实现 L278](../../../../src/modules/economy/Economy.cpp#L278)。
- `getName()` → `string`；[绑定实现 L241](../../../../src/modules/economy/Economy.cpp#L241)。
- `getStockMax(id: string)` → `dynamic`；[绑定实现 L250](../../../../src/modules/economy/Economy.cpp#L250)。
- `getTypeId(index: int)` → `string`；[绑定实现 L264](../../../../src/modules/economy/Economy.cpp#L264)。
- `hasMarket(id: string)` → `dynamic`；[绑定实现 L272](../../../../src/modules/economy/Economy.cpp#L272)。
- `hasType(id: string)` → `dynamic`；[绑定实现 L249](../../../../src/modules/economy/Economy.cpp#L249)。
- `isMarketEnabled(id: string)` → `dynamic`；[绑定实现 L279](../../../../src/modules/economy/Economy.cpp#L279)。
- `marketCount()` → `dynamic`；[绑定实现 L271](../../../../src/modules/economy/Economy.cpp#L271)。
- `typeCount()` → `dynamic`；[绑定实现 L248](../../../../src/modules/economy/Economy.cpp#L248)。
- `unpublishGameplay(instanceId: string)` → `dynamic`；[绑定实现 L316](../../../../src/modules/economy/Economy.cpp#L316)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
