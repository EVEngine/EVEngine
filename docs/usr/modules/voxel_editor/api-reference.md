# voxel_editor：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## VoxelCatalogEditor

- `deleteSelectedModel()` → `dynamic`；[绑定实现 L527](../../../../src/modules/voxel/editor/VoxelCatalogEditor.cpp#L527)。
- `getJoinPartnerCount()` → `dynamic`；[绑定实现 L587](../../../../src/modules/voxel/editor/VoxelCatalogEditor.cpp#L587)。
- `getJoinPartnerId(index: int)` → `dynamic`；[绑定实现 L589](../../../../src/modules/voxel/editor/VoxelCatalogEditor.cpp#L589)。
- `getModelCount()` → `dynamic`；[绑定实现 L539](../../../../src/modules/voxel/editor/VoxelCatalogEditor.cpp#L539)。
- `getModelFill(index: int)` → `dynamic`；[绑定实现 L547](../../../../src/modules/voxel/editor/VoxelCatalogEditor.cpp#L547)。
- `getModelId(index: int)` → `dynamic`；[绑定实现 L541](../../../../src/modules/voxel/editor/VoxelCatalogEditor.cpp#L541)。
- `getModelName(index: int)` → `dynamic`；[绑定实现 L544](../../../../src/modules/voxel/editor/VoxelCatalogEditor.cpp#L544)。
- `getModelSelected(index: int)` → `dynamic`；[绑定实现 L550](../../../../src/modules/voxel/editor/VoxelCatalogEditor.cpp#L550)。
- `getModelSizeX()` → `dynamic`；[绑定实现 L561](../../../../src/modules/voxel/editor/VoxelCatalogEditor.cpp#L561)。
- `getModelSizeY()` → `dynamic`；[绑定实现 L563](../../../../src/modules/voxel/editor/VoxelCatalogEditor.cpp#L563)。
- `getModelSizeZ()` → `dynamic`；[绑定实现 L565](../../../../src/modules/voxel/editor/VoxelCatalogEditor.cpp#L565)。
- `getScreenVoxelCount()` → `dynamic`；[绑定实现 L567](../../../../src/modules/voxel/editor/VoxelCatalogEditor.cpp#L567)。
- `getScreenVoxelH(index: int)` → `dynamic`；[绑定实现 L578](../../../../src/modules/voxel/editor/VoxelCatalogEditor.cpp#L578)。
- `getScreenVoxelW(index: int)` → `dynamic`；[绑定实现 L575](../../../../src/modules/voxel/editor/VoxelCatalogEditor.cpp#L575)。
- `getScreenVoxelX(index: int)` → `dynamic`；[绑定实现 L569](../../../../src/modules/voxel/editor/VoxelCatalogEditor.cpp#L569)。
- `getScreenVoxelY(index: int)` → `dynamic`；[绑定实现 L572](../../../../src/modules/voxel/editor/VoxelCatalogEditor.cpp#L572)。
- `getSelectedFace()` → `dynamic`；[绑定实现 L537](../../../../src/modules/voxel/editor/VoxelCatalogEditor.cpp#L537)。
- `getSelectedId()` → `dynamic`；[绑定实现 L532](../../../../src/modules/voxel/editor/VoxelCatalogEditor.cpp#L532)。
- `getSelectedSocketKind()` → `dynamic`；[绑定实现 L584](../../../../src/modules/voxel/editor/VoxelCatalogEditor.cpp#L584)。
- `getSelectedSocketTag()` → `dynamic`；[绑定实现 L581](../../../../src/modules/voxel/editor/VoxelCatalogEditor.cpp#L581)。
- `getTool()` → `dynamic`；[绑定实现 L535](../../../../src/modules/voxel/editor/VoxelCatalogEditor.cpp#L535)。
- `getVoxelCount()` → `dynamic`；[绑定实现 L553](../../../../src/modules/voxel/editor/VoxelCatalogEditor.cpp#L553)。
- `getVoxelX(index: int)` → `dynamic`；[绑定实现 L555](../../../../src/modules/voxel/editor/VoxelCatalogEditor.cpp#L555)。
- `getVoxelY(index: int)` → `dynamic`；[绑定实现 L557](../../../../src/modules/voxel/editor/VoxelCatalogEditor.cpp#L557)。
- `getVoxelZ(index: int)` → `dynamic`；[绑定实现 L559](../../../../src/modules/voxel/editor/VoxelCatalogEditor.cpp#L559)。
- `orbit(yaw: float, pitch: float)` → `dynamic`；[绑定实现 L499](../../../../src/modules/voxel/editor/VoxelCatalogEditor.cpp#L499)。
- `pointerDown(x: float, y: float)` → `dynamic`；[绑定实现 L502](../../../../src/modules/voxel/editor/VoxelCatalogEditor.cpp#L502)。
- `pointerWorldRay(ox: float, oy: float, oz: float, dx: float, dy: float, dz: float)` → `dynamic`；[绑定实现 L505](../../../../src/modules/voxel/editor/VoxelCatalogEditor.cpp#L505)。
- `selectFace(face: int)` → `dynamic`；[绑定实现 L519](../../../../src/modules/voxel/editor/VoxelCatalogEditor.cpp#L519)。
- `selectModel(id: string)` → `dynamic`；[绑定实现 L489](../../../../src/modules/voxel/editor/VoxelCatalogEditor.cpp#L489)。
- `setSelectedSocket(tag: string, kind: string)` → `dynamic`；[绑定实现 L514](../../../../src/modules/voxel/editor/VoxelCatalogEditor.cpp#L514)。
- `setTool(tool: string)` → `dynamic`；[绑定实现 L492](../../../../src/modules/voxel/editor/VoxelCatalogEditor.cpp#L492)。
- `setViewport(width: float, height: float)` → `dynamic`；[绑定实现 L495](../../../../src/modules/voxel/editor/VoxelCatalogEditor.cpp#L495)。
- `setVoxel(x: int, y: int, z: int, occupied: bool)` → `dynamic`；[绑定实现 L510](../../../../src/modules/voxel/editor/VoxelCatalogEditor.cpp#L510)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
