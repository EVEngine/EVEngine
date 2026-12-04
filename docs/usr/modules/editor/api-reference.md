# editor：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## EditorDock

- `getRegionSize(region: string)` → `float`；[绑定实现 L546](../../../../src/modules/editor/Editor.cpp#L546)。

## EditorHost

- `autoMount()` → `dynamic`；[绑定实现 L793](../../../../src/modules/editor/Editor.cpp#L793)。
- `exportMcp()` → `dynamic`；[绑定实现 L809](../../../../src/modules/editor/Editor.cpp#L809)。
- `focusUndoOwner(owner: string)` → `dynamic`；[绑定实现 L810](../../../../src/modules/editor/Editor.cpp#L810)。
- `isMounted(owner: string)` → `dynamic`；[绑定实现 L805](../../../../src/modules/editor/Editor.cpp#L805)。
- `unmount(owner: string)` → `dynamic`；[绑定实现 L803](../../../../src/modules/editor/Editor.cpp#L803)。

## EditorInspector

- `addBool(id: string, label: string, value: bool)` → `void`；[绑定实现 L515](../../../../src/modules/editor/Editor.cpp#L515)。
- `addString(id: string, label: string, value: string)` → `void`；[绑定实现 L516](../../../../src/modules/editor/Editor.cpp#L516)。
- `clearAllDirty()` → `void`；[绑定实现 L540](../../../../src/modules/editor/Editor.cpp#L540)。
- `getBool(id: string)` → `bool`；[绑定实现 L531](../../../../src/modules/editor/Editor.cpp#L531)。
- `getChoice(id: string)` → `string`；[绑定实现 L535](../../../../src/modules/editor/Editor.cpp#L535)。
- `getChoicesCsv(id: string)` → `string`；[绑定实现 L537](../../../../src/modules/editor/Editor.cpp#L537)。
- `getFieldCount()` → `int`；[绑定实现 L518](../../../../src/modules/editor/Editor.cpp#L518)。
- `getFieldId(index: int)` → `string`；[绑定实现 L520](../../../../src/modules/editor/Editor.cpp#L520)。
- `getFieldKind(index: int)` → `string`；[绑定实现 L519](../../../../src/modules/editor/Editor.cpp#L519)。
- `getFieldLabel(index: int)` → `string`；[绑定实现 L521](../../../../src/modules/editor/Editor.cpp#L521)。
- `getFloat3X(id: string)` → `float`；[绑定实现 L527](../../../../src/modules/editor/Editor.cpp#L527)。
- `getFloat3Y(id: string)` → `float`；[绑定实现 L528](../../../../src/modules/editor/Editor.cpp#L528)。
- `getFloat3Z(id: string)` → `float`；[绑定实现 L529](../../../../src/modules/editor/Editor.cpp#L529)。
- `getFloatMax(id: string)` → `float`；[绑定实现 L525](../../../../src/modules/editor/Editor.cpp#L525)。
- `getFloatMin(id: string)` → `float`；[绑定实现 L524](../../../../src/modules/editor/Editor.cpp#L524)。
- `getFloatStep(id: string)` → `float`；[绑定实现 L526](../../../../src/modules/editor/Editor.cpp#L526)。
- `getString(id: string)` → `string`；[绑定实现 L533](../../../../src/modules/editor/Editor.cpp#L533)。
- `isDirty(id: string)` → `bool`；[绑定实现 L538](../../../../src/modules/editor/Editor.cpp#L538)。
- `pollChangedId()` → `string`；[绑定实现 L541](../../../../src/modules/editor/Editor.cpp#L541)。
- `setChoice(id: string, value: string)` → `void`；[绑定实现 L536](../../../../src/modules/editor/Editor.cpp#L536)。
- `setFloat3(id: string, x: float, y: float, z: float)` → `void`；[绑定实现 L530](../../../../src/modules/editor/Editor.cpp#L530)。

## GizmoManager

- `getBoundEnabled()` → `bool`；[绑定实现 L484](../../../../src/modules/editor/Editor.cpp#L484)。
- `getPositionEnabled()` → `bool`；[绑定实现 L481](../../../../src/modules/editor/Editor.cpp#L481)。
- `getRotationEnabled()` → `bool`；[绑定实现 L482](../../../../src/modules/editor/Editor.cpp#L482)。
- `getScaleEnabled()` → `bool`；[绑定实现 L483](../../../../src/modules/editor/Editor.cpp#L483)。
- `isAttached()` → `bool`；[绑定实现 L487](../../../../src/modules/editor/Editor.cpp#L487)。
- `isHovered()` → `bool`；[绑定实现 L493](../../../../src/modules/editor/Editor.cpp#L493)。
- `setBoundEnabled(enabled: bool)` → `void`；[绑定实现 L480](../../../../src/modules/editor/Editor.cpp#L480)。

## TransformGizmo

- `getActiveAxis()` → `string`；[绑定实现 L455](../../../../src/modules/editor/Editor.cpp#L455)。
- `getBoundsMaxX()` → `float`；[绑定实现 L437](../../../../src/modules/editor/Editor.cpp#L437)。
- `getBoundsMaxY()` → `float`；[绑定实现 L438](../../../../src/modules/editor/Editor.cpp#L438)。
- `getBoundsMaxZ()` → `float`；[绑定实现 L439](../../../../src/modules/editor/Editor.cpp#L439)。
- `getBoundsMinX()` → `float`；[绑定实现 L434](../../../../src/modules/editor/Editor.cpp#L434)。
- `getBoundsMinY()` → `float`；[绑定实现 L435](../../../../src/modules/editor/Editor.cpp#L435)。
- `getBoundsMinZ()` → `float`；[绑定实现 L436](../../../../src/modules/editor/Editor.cpp#L436)。
- `getHoverAxis()` → `string`；[绑定实现 L456](../../../../src/modules/editor/Editor.cpp#L456)。
- `getMatrix(index: int)` → `float`；[绑定实现 L448](../../../../src/modules/editor/Editor.cpp#L448)。
- `getPartAxis(index: int)` → `string`；[绑定实现 L460](../../../../src/modules/editor/Editor.cpp#L460)。
- `getPartColorA(index: int)` → `float`；[绑定实现 L464](../../../../src/modules/editor/Editor.cpp#L464)。
- `getPartColorB(index: int)` → `float`；[绑定实现 L463](../../../../src/modules/editor/Editor.cpp#L463)。
- `getPartColorG(index: int)` → `float`；[绑定实现 L462](../../../../src/modules/editor/Editor.cpp#L462)。
- `getPartColorR(index: int)` → `float`；[绑定实现 L461](../../../../src/modules/editor/Editor.cpp#L461)。
- `getPartDirX(index: int)` → `float`；[绑定实现 L468](../../../../src/modules/editor/Editor.cpp#L468)。
- `getPartDirY(index: int)` → `float`；[绑定实现 L469](../../../../src/modules/editor/Editor.cpp#L469)。
- `getPartDirZ(index: int)` → `float`；[绑定实现 L470](../../../../src/modules/editor/Editor.cpp#L470)。
- `getPartLength(index: int)` → `float`；[绑定实现 L471](../../../../src/modules/editor/Editor.cpp#L471)。
- `getPartOriginX(index: int)` → `float`；[绑定实现 L465](../../../../src/modules/editor/Editor.cpp#L465)。
- `getPartOriginY(index: int)` → `float`；[绑定实现 L466](../../../../src/modules/editor/Editor.cpp#L466)。
- `getPartOriginZ(index: int)` → `float`；[绑定实现 L467](../../../../src/modules/editor/Editor.cpp#L467)。
- `getPartRadius(index: int)` → `float`；[绑定实现 L472](../../../../src/modules/editor/Editor.cpp#L472)。
- `getPositionX()` → `float`；[绑定实现 L422](../../../../src/modules/editor/Editor.cpp#L422)。
- `getPositionY()` → `float`；[绑定实现 L423](../../../../src/modules/editor/Editor.cpp#L423)。
- `getPositionZ()` → `float`；[绑定实现 L424](../../../../src/modules/editor/Editor.cpp#L424)。
- `getRotationX()` → `float`；[绑定实现 L426](../../../../src/modules/editor/Editor.cpp#L426)。
- `getRotationY()` → `float`；[绑定实现 L427](../../../../src/modules/editor/Editor.cpp#L427)。
- `getRotationZ()` → `float`；[绑定实现 L428](../../../../src/modules/editor/Editor.cpp#L428)。
- `getScaleX()` → `float`；[绑定实现 L430](../../../../src/modules/editor/Editor.cpp#L430)。
- `getScaleY()` → `float`；[绑定实现 L431](../../../../src/modules/editor/Editor.cpp#L431)。
- `getScaleZ()` → `float`；[绑定实现 L432](../../../../src/modules/editor/Editor.cpp#L432)。
- `getSize()` → `float`；[绑定实现 L420](../../../../src/modules/editor/Editor.cpp#L420)。
- `getSnapRotate()` → `float`；[绑定实现 L446](../../../../src/modules/editor/Editor.cpp#L446)。
- `getSnapScale()` → `float`；[绑定实现 L447](../../../../src/modules/editor/Editor.cpp#L447)。
- `getSnapTranslateX()` → `float`；[绑定实现 L443](../../../../src/modules/editor/Editor.cpp#L443)。
- `getSnapTranslateY()` → `float`；[绑定实现 L444](../../../../src/modules/editor/Editor.cpp#L444)。
- `getSnapTranslateZ()` → `float`；[绑定实现 L445](../../../../src/modules/editor/Editor.cpp#L445)。
- `getSpace()` → `string`；[绑定实现 L418](../../../../src/modules/editor/Editor.cpp#L418)。
- `isHovered()` → `bool`；[绑定实现 L454](../../../../src/modules/editor/Editor.cpp#L454)。
- `setSnapRotate(degrees: float)` → `void`；[绑定实现 L441](../../../../src/modules/editor/Editor.cpp#L441)。
- `setSnapScale(s: float)` → `void`；[绑定实现 L442](../../../../src/modules/editor/Editor.cpp#L442)。
- `setSnapTranslate(x: float, y: float, z: float)` → `void`；[绑定实现 L440](../../../../src/modules/editor/Editor.cpp#L440)。

## 接收者见绑定源码

- `getName()` → `string`；[绑定实现 L874](../../../../src/modules/editor/Editor.cpp#L874)。
- `newHost(id: string, title: string)` → `dynamic`；[绑定实现 L885](../../../../src/modules/editor/Editor.cpp#L885)。
- `registerAutomatedScriptCommand(id: string, displayName: string, category: string, panelCapability: string, panelContext: string, callback: dynamic)` → `bool`；[绑定实现 L915](../../../../src/modules/editor/Editor.cpp#L915)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
