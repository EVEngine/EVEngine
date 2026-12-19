# policyregistry：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## PolicyDescriptor

- `getDomain()` → `dynamic`；[绑定实现 L686](../../../../src/modules/policyregistry/PolicyRegistry.cpp#L686)。
- `getGeneration()` → `dynamic`；[绑定实现 L697](../../../../src/modules/policyregistry/PolicyRegistry.cpp#L697)。
- `getKind()` → `dynamic`；[绑定实现 L693](../../../../src/modules/policyregistry/PolicyRegistry.cpp#L693)。
- `getMetadataJson()` → `dynamic`；[绑定实现 L696](../../../../src/modules/policyregistry/PolicyRegistry.cpp#L696)。
- `getPriority()` → `dynamic`；[绑定实现 L691](../../../../src/modules/policyregistry/PolicyRegistry.cpp#L691)。
- `getSchemaId()` → `dynamic`；[绑定实现 L695](../../../../src/modules/policyregistry/PolicyRegistry.cpp#L695)。
- `getVersion()` → `dynamic`；[绑定实现 L688](../../../../src/modules/policyregistry/PolicyRegistry.cpp#L688)。
- `isEnabled()` → `dynamic`；[绑定实现 L692](../../../../src/modules/policyregistry/PolicyRegistry.cpp#L692)。

## PolicyEvent

- `getDomain()` → `dynamic`；[绑定实现 L709](../../../../src/modules/policyregistry/PolicyRegistry.cpp#L709)。
- `getGeneration()` → `dynamic`；[绑定实现 L713](../../../../src/modules/policyregistry/PolicyRegistry.cpp#L713)。
- `getPolicyName()` → `dynamic`；[绑定实现 L710](../../../../src/modules/policyregistry/PolicyRegistry.cpp#L710)。
- `getSequence()` → `dynamic`；[绑定实现 L706](../../../../src/modules/policyregistry/PolicyRegistry.cpp#L706)。
- `getVersion()` → `dynamic`；[绑定实现 L711](../../../../src/modules/policyregistry/PolicyRegistry.cpp#L711)。
- `isEnabled()` → `dynamic`；[绑定实现 L716](../../../../src/modules/policyregistry/PolicyRegistry.cpp#L716)。

## PolicyRegistry

- `atDomain(d: string, i: int)` → `dynamic`；[绑定实现 L829](../../../../src/modules/policyregistry/PolicyRegistry.cpp#L829)。
- `clearEvents()` → `void`；[绑定实现 L835](../../../../src/modules/policyregistry/PolicyRegistry.cpp#L835)。
- `countDomain(domain: string)` → `int`；[绑定实现 L827](../../../../src/modules/policyregistry/PolicyRegistry.cpp#L827)。
- `enable(domain: string, policyName: string, enabled: bool)` → `dynamic`；[绑定实现 L762](../../../../src/modules/policyregistry/PolicyRegistry.cpp#L762)。
- `eventAt(i: int)` → `dynamic`；[绑定实现 L833](../../../../src/modules/policyregistry/PolicyRegistry.cpp#L833)。
- `eventCount()` → `int`；[绑定实现 L832](../../../../src/modules/policyregistry/PolicyRegistry.cpp#L832)。
- `generationOf(domain: string, policyName: string)` → `dynamic`；[绑定实现 L845](../../../../src/modules/policyregistry/PolicyRegistry.cpp#L845)。
- `remove(domain: string, policyName: string)` → `dynamic`；[绑定实现 L751](../../../../src/modules/policyregistry/PolicyRegistry.cpp#L751)。
- `size()` → `int`；[绑定实现 L826](../../../../src/modules/policyregistry/PolicyRegistry.cpp#L826)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
