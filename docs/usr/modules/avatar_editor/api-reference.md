# avatar_editor：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## AvatarDocumentEditor

- `createExpression(id: string, name: string)` → `dynamic`；[绑定实现 L545](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L545)。
- `createLayer(id: string, name: string)` → `dynamic`；[绑定实现 L527](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L527)。
- `createParameter(id: string, name: string)` → `dynamic`；[绑定实现 L536](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L536)。
- `deleteSelectedExpression()` → `dynamic`；[绑定实现 L550](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L550)。
- `deleteSelectedLayer()` → `dynamic`；[绑定实现 L532](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L532)。
- `deleteSelectedParameter()` → `dynamic`；[绑定实现 L541](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L541)。
- `getExpressionChannelCount(index: int)` → `dynamic`；[绑定实现 L647](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L647)。
- `getExpressionChannelName(expression: int, channel: int)` → `dynamic`；[绑定实现 L650](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L650)。
- `getExpressionCount()` → `dynamic`；[绑定实现 L636](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L636)。
- `getExpressionId(index: int)` → `dynamic`；[绑定实现 L638](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L638)。
- `getExpressionName(index: int)` → `dynamic`；[绑定实现 L641](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L641)。
- `getExpressionSelected(index: int)` → `dynamic`；[绑定实现 L644](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L644)。
- `getKind()` → `dynamic`；[绑定实现 L558](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L558)。
- `getLayerCount()` → `dynamic`；[绑定实现 L566](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L566)。
- `getLayerId(index: int)` → `dynamic`；[绑定实现 L568](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L568)。
- `getLayerName(index: int)` → `dynamic`；[绑定实现 L571](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L571)。
- `getLayerSelected(index: int)` → `dynamic`；[绑定实现 L580](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L580)。
- `getLayerVisible(index: int)` → `dynamic`；[绑定实现 L574](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L574)。
- `getLayerZ(index: int)` → `dynamic`；[绑定实现 L577](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L577)。
- `getParameterCount()` → `dynamic`；[绑定实现 L616](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L616)。
- `getParameterId(index: int)` → `dynamic`；[绑定实现 L618](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L618)。
- `getParameterMaximum(index: int)` → `dynamic`；[绑定实现 L630](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L630)。
- `getParameterMinimum(index: int)` → `dynamic`；[绑定实现 L627](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L627)。
- `getParameterName(index: int)` → `dynamic`；[绑定实现 L621](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L621)。
- `getParameterSelected(index: int)` → `dynamic`；[绑定实现 L633](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L633)。
- `getParameterValue(index: int)` → `dynamic`；[绑定实现 L624](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L624)。
- `getPreviewA(index: int)` → `dynamic`；[绑定实现 L607](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L607)。
- `getPreviewB(index: int)` → `dynamic`；[绑定实现 L604](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L604)。
- `getPreviewG(index: int)` → `dynamic`；[绑定实现 L601](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L601)。
- `getPreviewH(index: int)` → `dynamic`；[绑定实现 L595](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L595)。
- `getPreviewLayerCount()` → `dynamic`；[绑定实现 L583](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L583)。
- `getPreviewName(index: int)` → `dynamic`；[绑定实现 L613](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L613)。
- `getPreviewR(index: int)` → `dynamic`；[绑定实现 L598](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L598)。
- `getPreviewRevision()` → `dynamic`；[绑定实现 L555](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L555)。
- `getPreviewSelected(index: int)` → `dynamic`；[绑定实现 L610](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L610)。
- `getPreviewW(index: int)` → `dynamic`；[绑定实现 L592](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L592)。
- `getPreviewX(index: int)` → `dynamic`；[绑定实现 L586](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L586)。
- `getPreviewY(index: int)` → `dynamic`；[绑定实现 L589](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L589)。
- `getSelectedId()` → `dynamic`；[绑定实现 L560](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L560)。
- `getSelectedType()` → `dynamic`；[绑定实现 L563](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L563)。
- `pointerDown(x: float, y: float)` → `dynamic`；[绑定实现 L513](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L513)。
- `selectExpression(id: string)` → `dynamic`；[绑定实现 L509](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L509)。
- `selectLayer(id: string)` → `dynamic`；[绑定实现 L503](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L503)。
- `selectParameter(id: string)` → `dynamic`；[绑定实现 L506](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L506)。
- `setLayerVisible(visible: bool)` → `dynamic`；[绑定实现 L516](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L516)。
- `setLayerZ(zIndex: int)` → `dynamic`；[绑定实现 L520](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L520)。
- `setParameterValue(value: float)` → `dynamic`；[绑定实现 L523](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L523)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
