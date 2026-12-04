# transaction：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## TransactionEvent

- `getDetail()` → `dynamic`；[绑定实现 L769](../../../../src/modules/transaction/Transaction.cpp#L769)。
- `getOperationId()` → `dynamic`；[绑定实现 L767](../../../../src/modules/transaction/Transaction.cpp#L767)。
- `getSequence()` → `dynamic`；[绑定实现 L765](../../../../src/modules/transaction/Transaction.cpp#L765)。
- `getTransactionId()` → `dynamic`；[绑定实现 L766](../../../../src/modules/transaction/Transaction.cpp#L766)。
- `getType()` → `dynamic`；[绑定实现 L768](../../../../src/modules/transaction/Transaction.cpp#L768)。

## TransactionLedger

- `count()` → `int`；[绑定实现 L862](../../../../src/modules/transaction/Transaction.cpp#L862)。

## TransactionOperation

- `getError()` → `dynamic`；[绑定实现 L762](../../../../src/modules/transaction/Transaction.cpp#L762)。
- `getId()` → `dynamic`；[绑定实现 L756](../../../../src/modules/transaction/Transaction.cpp#L756)。
- `getPayload()` → `dynamic`；[绑定实现 L759](../../../../src/modules/transaction/Transaction.cpp#L759)。
- `getTarget()` → `dynamic`；[绑定实现 L758](../../../../src/modules/transaction/Transaction.cpp#L758)。
- `isChecked()` → `dynamic`；[绑定实现 L760](../../../../src/modules/transaction/Transaction.cpp#L760)。
- `isValid()` → `dynamic`；[绑定实现 L761](../../../../src/modules/transaction/Transaction.cpp#L761)。

## TransactionPlan

- `eventAt(i: int)` → `Event`；[绑定实现 L829](../../../../src/modules/transaction/Transaction.cpp#L829)。
- `eventCount()` → `int`；[绑定实现 L828](../../../../src/modules/transaction/Transaction.cpp#L828)。
- `fail(error: string)` → `dynamic`；[绑定实现 L814](../../../../src/modules/transaction/Transaction.cpp#L814)。
- `findOperation(id: string)` → `TransactionOperation`；[绑定实现 L825](../../../../src/modules/transaction/Transaction.cpp#L825)。
- `getCausation()` → `string`；[绑定实现 L775](../../../../src/modules/transaction/Transaction.cpp#L775)。
- `getCorrelation()` → `string`；[绑定实现 L774](../../../../src/modules/transaction/Transaction.cpp#L774)。
- `getError()` → `string`；[绑定实现 L821](../../../../src/modules/transaction/Transaction.cpp#L821)。
- `getId()` → `string`；[绑定实现 L772](../../../../src/modules/transaction/Transaction.cpp#L772)。
- `markInvalid(id: string, error: string)` → `dynamic`；[绑定实现 L786](../../../../src/modules/transaction/Transaction.cpp#L786)。
- `operationCount()` → `int`；[绑定实现 L822](../../../../src/modules/transaction/Transaction.cpp#L822)。

## 接收者见绑定源码

- `getName()` → `string`；[绑定实现 L903](../../../../src/modules/transaction/Transaction.cpp#L903)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
