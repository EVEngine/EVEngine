# biome_editor：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## BiomeRulesEditor

- `addExclusion(spatialAsset: string)` → `dynamic`；[绑定实现 L136](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L136)。
- `createAsset(id: string, asset: string)` → `dynamic`；[绑定实现 L127](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L127)。
- `createLayer(id: string, name: string)` → `dynamic`；[绑定实现 L118](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L118)。
- `deleteSelectedAsset()` → `dynamic`；[绑定实现 L132](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L132)。
- `deleteSelectedLayer()` → `dynamic`；[绑定实现 L123](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L123)。
- `getAssetCount()` → `dynamic`；[绑定实现 L188](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L188)。
- `getAssetId(index: int)` → `dynamic`；[绑定实现 L190](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L190)。
- `getAssetRef(index: int)` → `dynamic`；[绑定实现 L193](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L193)。
- `getAssetSelected(index: int)` → `dynamic`；[绑定实现 L199](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L199)。
- `getAssetWeight(index: int)` → `dynamic`；[绑定实现 L196](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L196)。
- `getExclusionAsset(index: int)` → `dynamic`；[绑定实现 L204](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L204)。
- `getExclusionCount()` → `dynamic`；[绑定实现 L202](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L202)。
- `getLayerCount()` → `dynamic`；[绑定实现 L171](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L171)。
- `getLayerDensity(index: int)` → `dynamic`；[绑定实现 L179](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L179)。
- `getLayerId(index: int)` → `dynamic`；[绑定实现 L173](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L173)。
- `getLayerName(index: int)` → `dynamic`；[绑定实现 L176](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L176)。
- `getLayerPriority(index: int)` → `dynamic`；[绑定实现 L182](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L182)。
- `getLayerSelected(index: int)` → `dynamic`；[绑定实现 L185](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L185)。
- `getPointAsset(index: int)` → `dynamic`；[绑定实现 L215](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L215)。
- `getPointCount()` → `dynamic`；[绑定实现 L207](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L207)。
- `getPointX(index: int)` → `dynamic`；[绑定实现 L209](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L209)。
- `getPointZ(index: int)` → `dynamic`；[绑定实现 L212](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L212)。
- `getPreviewRevision()` → `dynamic`；[绑定实现 L157](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L157)。
- `getSeed()` → `dynamic`；[绑定实现 L160](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L160)。
- `getSelectedId()` → `dynamic`；[绑定实现 L165](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L165)。
- `getSelectedType()` → `dynamic`；[绑定实现 L168](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L168)。
- `getSpacing()` → `dynamic`；[绑定实现 L163](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L163)。
- `removeExclusion(spatialAsset: string)` → `dynamic`；[绑定实现 L140](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L140)。
- `selectAsset(id: string)` → `dynamic`；[绑定实现 L103](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L103)。
- `selectLayer(id: string)` → `dynamic`；[绑定实现 L100](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L100)。
- `setAssetWeight(weight: float)` → `dynamic`；[绑定实现 L114](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L114)。
- `setLayerDensity(density: float)` → `dynamic`；[绑定实现 L106](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L106)。
- `setLayerPriority(priority: int)` → `dynamic`；[绑定实现 L110](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L110)。
- `setSeed(seed: int)` → `dynamic`；[绑定实现 L144](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L144)。
- `setSpacing(spacing: float)` → `dynamic`；[绑定实现 L153](../../../../src/modules/procgen/biome/editor/BiomeRulesEditorScriptBindings.cpp#L153)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
