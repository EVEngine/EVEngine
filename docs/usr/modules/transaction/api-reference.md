# transaction：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## TransactionEvent

- `getDetail()` → `dynamic`；[绑定实现 L776](../../../../src/modules/transaction/Transaction.cpp#L776)。
- `getOperationId()` → `dynamic`；[绑定实现 L774](../../../../src/modules/transaction/Transaction.cpp#L774)。
- `getTransactionId()` → `dynamic`；[绑定实现 L773](../../../../src/modules/transaction/Transaction.cpp#L773)。
- `getType()` → `dynamic`；[绑定实现 L775](../../../../src/modules/transaction/Transaction.cpp#L775)。

## TransactionLedger

- `count()` → `int`；[绑定实现 L869](../../../../src/modules/transaction/Transaction.cpp#L869)。

## TransactionOperation

- `getError()` → `dynamic`；[绑定实现 L769](../../../../src/modules/transaction/Transaction.cpp#L769)。
- `getId()` → `dynamic`；[绑定实现 L763](../../../../src/modules/transaction/Transaction.cpp#L763)。
- `getPayload()` → `dynamic`；[绑定实现 L766](../../../../src/modules/transaction/Transaction.cpp#L766)。
- `getTarget()` → `dynamic`；[绑定实现 L765](../../../../src/modules/transaction/Transaction.cpp#L765)。
- `isChecked()` → `dynamic`；[绑定实现 L767](../../../../src/modules/transaction/Transaction.cpp#L767)。
- `isValid()` → `dynamic`；[绑定实现 L768](../../../../src/modules/transaction/Transaction.cpp#L768)。

## TransactionPlan

- `fail(error: string)` → `dynamic`；[绑定实现 L821](../../../../src/modules/transaction/Transaction.cpp#L821)。
- `findOperation(id: string)` → `TransactionOperation`；[绑定实现 L832](../../../../src/modules/transaction/Transaction.cpp#L832)。
- `getCausation()` → `string`；[绑定实现 L782](../../../../src/modules/transaction/Transaction.cpp#L782)。
- `getCorrelation()` → `string`；[绑定实现 L781](../../../../src/modules/transaction/Transaction.cpp#L781)。
- `getError()` → `string`；[绑定实现 L828](../../../../src/modules/transaction/Transaction.cpp#L828)。
- `getId()` → `string`；[绑定实现 L779](../../../../src/modules/transaction/Transaction.cpp#L779)。
- `markInvalid(id: string, error: string)` → `dynamic`；[绑定实现 L793](../../../../src/modules/transaction/Transaction.cpp#L793)。
- `operationCount()` → `int`；[绑定实现 L829](../../../../src/modules/transaction/Transaction.cpp#L829)。

## 接收者见绑定源码

- `getName()` → `string`；[绑定实现 L911](../../../../src/modules/transaction/Transaction.cpp#L911)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
