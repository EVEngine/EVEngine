# biome_editor：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## BiomeRulesEditor

- `addExclusion(spatialAsset: string)` → `dynamic`；[绑定实现 L135](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L135)。
- `createAsset(id: string, asset: string)` → `dynamic`；[绑定实现 L126](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L126)。
- `createLayer(id: string, name: string)` → `dynamic`；[绑定实现 L117](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L117)。
- `deleteSelectedAsset()` → `dynamic`；[绑定实现 L131](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L131)。
- `deleteSelectedLayer()` → `dynamic`；[绑定实现 L122](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L122)。
- `getAssetCount()` → `dynamic`；[绑定实现 L181](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L181)。
- `getAssetId(index: int)` → `dynamic`；[绑定实现 L183](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L183)。
- `getAssetRef(index: int)` → `dynamic`；[绑定实现 L186](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L186)。
- `getAssetSelected(index: int)` → `dynamic`；[绑定实现 L192](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L192)。
- `getAssetWeight(index: int)` → `dynamic`；[绑定实现 L189](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L189)。
- `getExclusionAsset(index: int)` → `dynamic`；[绑定实现 L197](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L197)。
- `getExclusionCount()` → `dynamic`；[绑定实现 L195](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L195)。
- `getLayerCount()` → `dynamic`；[绑定实现 L164](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L164)。
- `getLayerDensity(index: int)` → `dynamic`；[绑定实现 L172](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L172)。
- `getLayerId(index: int)` → `dynamic`；[绑定实现 L166](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L166)。
- `getLayerName(index: int)` → `dynamic`；[绑定实现 L169](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L169)。
- `getLayerPriority(index: int)` → `dynamic`；[绑定实现 L175](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L175)。
- `getLayerSelected(index: int)` → `dynamic`；[绑定实现 L178](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L178)。
- `getPointAsset(index: int)` → `dynamic`；[绑定实现 L208](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L208)。
- `getPointCount()` → `dynamic`；[绑定实现 L200](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L200)。
- `getPointX(index: int)` → `dynamic`；[绑定实现 L202](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L202)。
- `getPointZ(index: int)` → `dynamic`；[绑定实现 L205](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L205)。
- `getPreviewRevision()` → `dynamic`；[绑定实现 L151](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L151)。
- `getSeed()` → `dynamic`；[绑定实现 L154](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L154)。
- `getSelectedId()` → `dynamic`；[绑定实现 L158](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L158)。
- `getSelectedType()` → `dynamic`；[绑定实现 L161](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L161)。
- `getSpacing()` → `dynamic`；[绑定实现 L156](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L156)。
- `removeExclusion(spatialAsset: string)` → `dynamic`；[绑定实现 L139](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L139)。
- `selectAsset(id: string)` → `dynamic`；[绑定实现 L102](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L102)。
- `selectLayer(id: string)` → `dynamic`；[绑定实现 L99](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L99)。
- `setAssetWeight(weight: float)` → `dynamic`；[绑定实现 L113](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L113)。
- `setLayerDensity(density: float)` → `dynamic`；[绑定实现 L105](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L105)。
- `setLayerPriority(priority: int)` → `dynamic`；[绑定实现 L109](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L109)。
- `setSeed(seed: int)` → `dynamic`；[绑定实现 L143](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L143)。
- `setSpacing(spacing: float)` → `dynamic`；[绑定实现 L147](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L147)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
