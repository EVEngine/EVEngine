# avatar_editor：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## AvatarDocumentEditor

- `createExpression(id: string, name: string)` → `dynamic`；[绑定实现 L542](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L542)。
- `createLayer(id: string, name: string)` → `dynamic`；[绑定实现 L524](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L524)。
- `createParameter(id: string, name: string)` → `dynamic`；[绑定实现 L533](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L533)。
- `deleteSelectedExpression()` → `dynamic`；[绑定实现 L547](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L547)。
- `deleteSelectedLayer()` → `dynamic`；[绑定实现 L529](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L529)。
- `deleteSelectedParameter()` → `dynamic`；[绑定实现 L538](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L538)。
- `getExpressionChannelCount(index: int)` → `dynamic`；[绑定实现 L644](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L644)。
- `getExpressionChannelName(expression: int, channel: int)` → `dynamic`；[绑定实现 L647](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L647)。
- `getExpressionCount()` → `dynamic`；[绑定实现 L633](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L633)。
- `getExpressionId(index: int)` → `dynamic`；[绑定实现 L635](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L635)。
- `getExpressionName(index: int)` → `dynamic`；[绑定实现 L638](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L638)。
- `getExpressionSelected(index: int)` → `dynamic`；[绑定实现 L641](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L641)。
- `getKind()` → `dynamic`；[绑定实现 L555](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L555)。
- `getLayerCount()` → `dynamic`；[绑定实现 L563](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L563)。
- `getLayerId(index: int)` → `dynamic`；[绑定实现 L565](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L565)。
- `getLayerName(index: int)` → `dynamic`；[绑定实现 L568](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L568)。
- `getLayerSelected(index: int)` → `dynamic`；[绑定实现 L577](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L577)。
- `getLayerVisible(index: int)` → `dynamic`；[绑定实现 L571](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L571)。
- `getLayerZ(index: int)` → `dynamic`；[绑定实现 L574](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L574)。
- `getParameterCount()` → `dynamic`；[绑定实现 L613](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L613)。
- `getParameterId(index: int)` → `dynamic`；[绑定实现 L615](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L615)。
- `getParameterMaximum(index: int)` → `dynamic`；[绑定实现 L627](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L627)。
- `getParameterMinimum(index: int)` → `dynamic`；[绑定实现 L624](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L624)。
- `getParameterName(index: int)` → `dynamic`；[绑定实现 L618](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L618)。
- `getParameterSelected(index: int)` → `dynamic`；[绑定实现 L630](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L630)。
- `getParameterValue(index: int)` → `dynamic`；[绑定实现 L621](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L621)。
- `getPreviewA(index: int)` → `dynamic`；[绑定实现 L604](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L604)。
- `getPreviewB(index: int)` → `dynamic`；[绑定实现 L601](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L601)。
- `getPreviewG(index: int)` → `dynamic`；[绑定实现 L598](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L598)。
- `getPreviewH(index: int)` → `dynamic`；[绑定实现 L592](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L592)。
- `getPreviewLayerCount()` → `dynamic`；[绑定实现 L580](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L580)。
- `getPreviewName(index: int)` → `dynamic`；[绑定实现 L610](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L610)。
- `getPreviewR(index: int)` → `dynamic`；[绑定实现 L595](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L595)。
- `getPreviewRevision()` → `int`；[绑定实现 L552](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L552)。
- `getPreviewSelected(index: int)` → `dynamic`；[绑定实现 L607](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L607)。
- `getPreviewW(index: int)` → `dynamic`；[绑定实现 L589](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L589)。
- `getPreviewX(index: int)` → `dynamic`；[绑定实现 L583](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L583)。
- `getPreviewY(index: int)` → `dynamic`；[绑定实现 L586](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L586)。
- `getSelectedId()` → `dynamic`；[绑定实现 L557](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L557)。
- `getSelectedType()` → `dynamic`；[绑定实现 L560](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L560)。
- `pointerDown(x: float, y: float)` → `dynamic`；[绑定实现 L510](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L510)。
- `selectExpression(id: string)` → `dynamic`；[绑定实现 L506](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L506)。
- `selectLayer(id: string)` → `dynamic`；[绑定实现 L500](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L500)。
- `selectParameter(id: string)` → `dynamic`；[绑定实现 L503](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L503)。
- `setLayerVisible(visible: bool)` → `dynamic`；[绑定实现 L513](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L513)。
- `setLayerZ(zIndex: int)` → `dynamic`；[绑定实现 L517](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L517)。
- `setParameterValue(value: float)` → `dynamic`；[绑定实现 L520](../../../../src/modules/avatar/editor/AvatarDocumentEditor.cpp#L520)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
