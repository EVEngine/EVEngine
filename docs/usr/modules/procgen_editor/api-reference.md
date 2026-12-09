# procgen_editor：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## MeshModifierEditor

- `getActiveTool()` → `dynamic`；[绑定实现 L378](../../../../src/modules/procgen/editor/ProcgenScriptEditor.cpp#L378)。
- `getTargetId()` → `dynamic`；[绑定实现 L377](../../../../src/modules/procgen/editor/ProcgenScriptEditor.cpp#L377)。
- `observeRevision(document: string, revision: int)` → `dynamic`；[绑定实现 L373](../../../../src/modules/procgen/editor/ProcgenScriptEditor.cpp#L373)。

## ProcgenScriptEditor

- `getBool(key: string)` → `dynamic`；[绑定实现 L486](../../../../src/modules/procgen/editor/ProcgenScriptEditor.cpp#L486)。
- `getDisplayName()` → `dynamic`；[绑定实现 L443](../../../../src/modules/procgen/editor/ProcgenScriptEditor.cpp#L443)。
- `getFloat(key: string)` → `dynamic`；[绑定实现 L483](../../../../src/modules/procgen/editor/ProcgenScriptEditor.cpp#L483)。
- `getInt(key: string)` → `dynamic`；[绑定实现 L480](../../../../src/modules/procgen/editor/ProcgenScriptEditor.cpp#L480)。
- `getKind()` → `dynamic`；[绑定实现 L446](../../../../src/modules/procgen/editor/ProcgenScriptEditor.cpp#L446)。
- `getModuleId()` → `dynamic`；[绑定实现 L437](../../../../src/modules/procgen/editor/ProcgenScriptEditor.cpp#L437)。
- `getModuleUri()` → `dynamic`；[绑定实现 L440](../../../../src/modules/procgen/editor/ProcgenScriptEditor.cpp#L440)。
- `getParamChoice(paramIndex: int, choiceIndex: int)` → `dynamic`；[绑定实现 L477](../../../../src/modules/procgen/editor/ProcgenScriptEditor.cpp#L477)。
- `getParamChoiceCount(index: int)` → `dynamic`；[绑定实现 L474](../../../../src/modules/procgen/editor/ProcgenScriptEditor.cpp#L474)。
- `getParamCount()` → `dynamic`；[绑定实现 L454](../../../../src/modules/procgen/editor/ProcgenScriptEditor.cpp#L454)。
- `getParamKey(index: int)` → `dynamic`；[绑定实现 L456](../../../../src/modules/procgen/editor/ProcgenScriptEditor.cpp#L456)。
- `getParamKind(index: int)` → `dynamic`；[绑定实现 L462](../../../../src/modules/procgen/editor/ProcgenScriptEditor.cpp#L462)。
- `getParamLabel(index: int)` → `dynamic`；[绑定实现 L459](../../../../src/modules/procgen/editor/ProcgenScriptEditor.cpp#L459)。
- `getParamMaximum(index: int)` → `dynamic`；[绑定实现 L468](../../../../src/modules/procgen/editor/ProcgenScriptEditor.cpp#L468)。
- `getParamMinimum(index: int)` → `dynamic`；[绑定实现 L465](../../../../src/modules/procgen/editor/ProcgenScriptEditor.cpp#L465)。
- `getParamStep(index: int)` → `dynamic`；[绑定实现 L471](../../../../src/modules/procgen/editor/ProcgenScriptEditor.cpp#L471)。
- `getPointCount()` → `dynamic`；[绑定实现 L497](../../../../src/modules/procgen/editor/ProcgenScriptEditor.cpp#L497)。
- `getPointSeed(index: int)` → `dynamic`；[绑定实现 L505](../../../../src/modules/procgen/editor/ProcgenScriptEditor.cpp#L505)。
- `getPointX(index: int)` → `dynamic`；[绑定实现 L499](../../../../src/modules/procgen/editor/ProcgenScriptEditor.cpp#L499)。
- `getPointZ(index: int)` → `dynamic`；[绑定实现 L502](../../../../src/modules/procgen/editor/ProcgenScriptEditor.cpp#L502)。
- `getPreviewFailureSummary()` → `dynamic`；[绑定实现 L451](../../../../src/modules/procgen/editor/ProcgenScriptEditor.cpp#L451)。
- `getPreviewRevision()` → `dynamic`；[绑定实现 L434](../../../../src/modules/procgen/editor/ProcgenScriptEditor.cpp#L434)。
- `getSelectedStage()` → `dynamic`；[绑定实现 L448](../../../../src/modules/procgen/editor/ProcgenScriptEditor.cpp#L448)。
- `getStageCount()` → `dynamic`；[绑定实现 L492](../../../../src/modules/procgen/editor/ProcgenScriptEditor.cpp#L492)。
- `getStageName(index: int)` → `dynamic`；[绑定实现 L494](../../../../src/modules/procgen/editor/ProcgenScriptEditor.cpp#L494)。
- `getString(key: string)` → `dynamic`；[绑定实现 L489](../../../../src/modules/procgen/editor/ProcgenScriptEditor.cpp#L489)。
- `isDirty()` → `dynamic`；[绑定实现 L431](../../../../src/modules/procgen/editor/ProcgenScriptEditor.cpp#L431)。
- `isLive()` → `dynamic`；[绑定实现 L432](../../../../src/modules/procgen/editor/ProcgenScriptEditor.cpp#L432)。
- `publishPreview(points: ProcgenPointSet, stage: string, expectedRevision: int)` → `dynamic`；[绑定实现 L403](../../../../src/modules/procgen/editor/ProcgenScriptEditor.cpp#L403)。
- `publishStage(points: ProcgenPointSet, stage: string)` → `dynamic`；[绑定实现 L409](../../../../src/modules/procgen/editor/ProcgenScriptEditor.cpp#L409)。
- `selectStage(stage: string)` → `dynamic`；[绑定实现 L420](../../../../src/modules/procgen/editor/ProcgenScriptEditor.cpp#L420)。
- `setBool(key: string, value: bool)` → `dynamic`；[绑定实现 L394](../../../../src/modules/procgen/editor/ProcgenScriptEditor.cpp#L394)。
- `setFloat(key: string, value: float)` → `dynamic`；[绑定实现 L390](../../../../src/modules/procgen/editor/ProcgenScriptEditor.cpp#L390)。
- `setInt(key: string, value: int)` → `dynamic`；[绑定实现 L387](../../../../src/modules/procgen/editor/ProcgenScriptEditor.cpp#L387)。
- `setLive(enabled: bool)` → `dynamic`；[绑定实现 L427](../../../../src/modules/procgen/editor/ProcgenScriptEditor.cpp#L427)。
- `setPointBudget(budget: int)` → `dynamic`；[绑定实现 L423](../../../../src/modules/procgen/editor/ProcgenScriptEditor.cpp#L423)。
- `setString(key: string, value: string)` → `dynamic`；[绑定实现 L398](../../../../src/modules/procgen/editor/ProcgenScriptEditor.cpp#L398)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
