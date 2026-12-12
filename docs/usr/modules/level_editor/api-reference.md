# level_editor：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## Brush

- `clearStamp()` → `void`；[绑定实现 L111](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L111)。
- `eraseAt(buffer: TileBuffer, tx: int, ty: int)` → `int`；[绑定实现 L113](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L113)。
- `floodFill(buffer: TileBuffer, tx: int, ty: int)` → `int`；[绑定实现 L114](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L114)。
- `getChangeCount()` → `int`；[绑定实现 L124](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L124)。
- `getChangeNewGid(index: int)` → `int`；[绑定实现 L128](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L128)。
- `getChangeOldGid(index: int)` → `int`；[绑定实现 L127](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L127)。
- `getChangeX(index: int)` → `int`；[绑定实现 L125](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L125)。
- `getChangeY(index: int)` → `int`；[绑定实现 L126](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L126)。
- `getEraseTile()` → `int`；[绑定实现 L105](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L105)。
- `getPreviewCount()` → `int`；[绑定实现 L120](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L120)。
- `getPreviewGid(index: int)` → `int`；[绑定实现 L123](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L123)。
- `getPreviewX(index: int)` → `int`；[绑定实现 L121](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L121)。
- `getPreviewY(index: int)` → `int`；[绑定实现 L122](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L122)。
- `getShape()` → `string`；[绑定实现 L101](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L101)。
- `getSize()` → `int`；[绑定实现 L99](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L99)。
- `getStampHeight()` → `int`；[绑定实现 L108](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L108)。
- `getStampTile(lx: int, ly: int)` → `int`；[绑定实现 L110](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L110)。
- `getStampWidth()` → `int`；[绑定实现 L107](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L107)。
- `getTile()` → `int`；[绑定实现 L103](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L103)。
- `getTool()` → `string`；[绑定实现 L97](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L97)。
- `paintAt(buffer: TileBuffer, tx: int, ty: int)` → `int`；[绑定实现 L112](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L112)。
- `paintLine(buffer: TileBuffer, x0: int, y0: int, x1: int, y1: int)` → `int`；[绑定实现 L115](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L115)。
- `paintRect(buffer: TileBuffer, x0: int, y0: int, x1: int, y1: int, filled: bool)` → `int`；[绑定实现 L116](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L116)。
- `previewAt(buffer: TileBuffer, tx: int, ty: int)` → `int`；[绑定实现 L117](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L117)。
- `previewLine(buffer: TileBuffer, x0: int, y0: int, x1: int, y1: int)` → `int`；[绑定实现 L118](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L118)。
- `previewRect(buffer: TileBuffer, x0: int, y0: int, x1: int, y1: int, filled: bool)` → `int`；[绑定实现 L119](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L119)。
- `setEraseTile(gid: int)` → `void`；[绑定实现 L104](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L104)。
- `setShape(shape: string)` → `void`；[绑定实现 L100](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L100)。
- `setSize(size: int)` → `void`；[绑定实现 L98](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L98)。
- `setStampSize(width: int, height: int)` → `void`；[绑定实现 L106](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L106)。
- `setStampTile(lx: int, ly: int, gid: int)` → `void`；[绑定实现 L109](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L109)。
- `setTile(gid: int)` → `void`；[绑定实现 L102](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L102)。
- `setTool(tool: string)` → `void`；[绑定实现 L96](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L96)。

## EditorHistory

- `applyLastToBuffer(buffer: TileBuffer)` → `bool`；[绑定实现 L147](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L147)。
- `beginGroup(name: string)` → `void`；[绑定实现 L137](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L137)。
- `canRedo()` → `bool`；[绑定实现 L142](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L142)。
- `canUndo()` → `bool`；[绑定实现 L141](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L141)。
- `clear()` → `void`；[绑定实现 L135](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L135)。
- `endGroup()` → `void`；[绑定实现 L139](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L139)。
- `getLastActionKind()` → `string`；[绑定实现 L149](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L149)。
- `getLastActionName()` → `string`；[绑定实现 L148](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L148)。
- `getLastPayload()` → `string`；[绑定实现 L150](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L150)。
- `getLastTileCount()` → `int`；[绑定实现 L151](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L151)。
- `getLastTileNewGid(index: int)` → `int`；[绑定实现 L155](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L155)。
- `getLastTileOldGid(index: int)` → `int`；[绑定实现 L154](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L154)。
- `getLastTileX(index: int)` → `int`；[绑定实现 L152](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L152)。
- `getLastTileY(index: int)` → `int`；[绑定实现 L153](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L153)。
- `getRedoCount()` → `int`；[绑定实现 L144](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L144)。
- `getUndoCount()` → `int`；[绑定实现 L143](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L143)。
- `isGrouping()` → `bool`；[绑定实现 L140](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L140)。
- `push(name: string, payload: string)` → `void`；[绑定实现 L136](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L136)。
- `recordTile(x: int, y: int, oldGid: int, newGid: int)` → `void`；[绑定实现 L138](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L138)。
- `redo()` → `bool`；[绑定实现 L146](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L146)。
- `undo()` → `bool`；[绑定实现 L145](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L145)。

## TileBuffer

- `clear()` → `void`；[绑定实现 L85](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L85)。
- `fill(gid: int)` → `void`；[绑定实现 L86](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L86)。
- `getGid(x: int, y: int)` → `int`；[绑定实现 L88](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L88)。
- `getHeight()` → `int`；[绑定实现 L83](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L83)。
- `getWidth()` → `int`；[绑定实现 L82](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L82)。
- `inBounds(x: int, y: int)` → `bool`；[绑定实现 L89](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L89)。
- `resize(width: int, height: int)` → `void`；[绑定实现 L84](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L84)。
- `setGid(x: int, y: int, gid: int)` → `void`；[绑定实现 L87](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L87)。

## TileBufferTarget

- `clearDirtyRegion()` → `void`；[绑定实现 L169](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L169)。
- `getHeight()` → `int`；[绑定实现 L166](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L166)。
- `getRevision()` → `dynamic`；[绑定实现 L163](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L163)。
- `getTargetId()` → `dynamic`；[绑定实现 L162](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L162)。
- `getWidth()` → `int`；[绑定实现 L165](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L165)。
- `readInt(x: int, y: int)` → `int`；[绑定实现 L167](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L167)。
- `writeInt(x: int, y: int, value: int)` → `FieldWriteStatus`；[绑定实现 L168](../../../../src/modules/map/level/editor/LevelEditorModule.cpp#L168)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
