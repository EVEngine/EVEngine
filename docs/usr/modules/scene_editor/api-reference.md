# scene_editor：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## SceneEditorSession

- `beginRelationPlacement(payload: dynamic)` → `dynamic`；[绑定实现 L610](../../../../src/modules/scene/editor/SceneEditorModule.cpp#L610)。
- `cachePhysicsPlacementCompound(object: string, resourceKey: string, parts: Array<dynamic>)` → `dynamic`；[绑定实现 L575](../../../../src/modules/scene/editor/SceneEditorModule.cpp#L575)。
- `cachePhysicsPlacementHull(object: string, vertices: Array<dynamic>, maxVertices: int)` → `dynamic`；[绑定实现 L567](../../../../src/modules/scene/editor/SceneEditorModule.cpp#L567)。
- `checkRelationPlacement()` → `dynamic`；[绑定实现 L629](../../../../src/modules/scene/editor/SceneEditorModule.cpp#L629)。
- `execute(command: string, payload: dynamic)` → `dynamic`；[绑定实现 L544](../../../../src/modules/scene/editor/SceneEditorModule.cpp#L544)。
- `geometryRevision(object: string)` → `dynamic`；[绑定实现 L618](../../../../src/modules/scene/editor/SceneEditorModule.cpp#L618)。
- `getRevision()` → `Revision`；[绑定实现 L566](../../../../src/modules/scene/editor/SceneEditorModule.cpp#L566)。
- `isPhysicsPlacementActive()` → `dynamic`；[绑定实现 L680](../../../../src/modules/scene/editor/SceneEditorModule.cpp#L680)。
- `prepareRelationVisibility(host: string, payload: dynamic)` → `dynamic`；[绑定实现 L623](../../../../src/modules/scene/editor/SceneEditorModule.cpp#L623)。
- `redo()` → `dynamic`；[绑定实现 L557](../../../../src/modules/scene/editor/SceneEditorModule.cpp#L557)。
- `removePhysicsPlacementHull(object: string)` → `dynamic`；[绑定实现 L598](../../../../src/modules/scene/editor/SceneEditorModule.cpp#L598)。
- `restoreJson(json: string)` → `dynamic`；[绑定实现 L559](../../../../src/modules/scene/editor/SceneEditorModule.cpp#L559)。
- `restorePhysicsPlacementColliderCacheJson(json: string)` → `dynamic`；[绑定实现 L594](../../../../src/modules/scene/editor/SceneEditorModule.cpp#L594)。
- `restrictCommands(commands: Array<dynamic>)` → `dynamic`；[绑定实现 L550](../../../../src/modules/scene/editor/SceneEditorModule.cpp#L550)。
- `saveJson()` → `string`；[绑定实现 L558](../../../../src/modules/scene/editor/SceneEditorModule.cpp#L558)。
- `savePhysicsPlacementColliderCacheJson()` → `string`；[绑定实现 L593](../../../../src/modules/scene/editor/SceneEditorModule.cpp#L593)。
- `snapshot()` → `dynamic`；[绑定实现 L562](../../../../src/modules/scene/editor/SceneEditorModule.cpp#L562)。
- `undo()` → `dynamic`；[绑定实现 L549](../../../../src/modules/scene/editor/SceneEditorModule.cpp#L549)。
- `updatePhysicsPlacement(x: float, y: float, z: float, dt: float)` → `dynamic`；[绑定实现 L634](../../../../src/modules/scene/editor/SceneEditorModule.cpp#L634)。
- `updatePhysicsPlacementPose(x: float, y: float, z: float, rotationX: float, rotationY: float, rotationZ: float, dt: float)` → `dynamic`；[绑定实现 L640](../../../../src/modules/scene/editor/SceneEditorModule.cpp#L640)。
- `updatePhysicsPlacementTransform(position: Array<dynamic>, rotation: Array<dynamic>, scale: Array<dynamic>, dt: float)` → `dynamic`；[绑定实现 L647](../../../../src/modules/scene/editor/SceneEditorModule.cpp#L647)。

## 接收者见绑定源码

- `createAuthoringSession(id: string)` → `dynamic`；[绑定实现 L14](../../../../src/modules/scene/editor/SceneAuthoringBindings.cpp#L14)。
- `inspectAuthoringSnapshot(snapshot: dynamic, id: string, bounds: dynamic)` → `dynamic`；[绑定实现 L28](../../../../src/modules/scene/editor/SceneAuthoringBindings.cpp#L28)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
