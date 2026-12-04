# scene：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## SceneNodeRef

- `getPositionX()` → `float`；[绑定实现 L1285](../../../../src/modules/scene/Scene.cpp#L1285)。
- `getPositionY()` → `float`；[绑定实现 L1286](../../../../src/modules/scene/Scene.cpp#L1286)。
- `getPositionZ()` → `float`；[绑定实现 L1287](../../../../src/modules/scene/Scene.cpp#L1287)。
- `getRotationPitch()` → `float`；[绑定实现 L1291](../../../../src/modules/scene/Scene.cpp#L1291)。
- `getRotationRoll()` → `float`；[绑定实现 L1292](../../../../src/modules/scene/Scene.cpp#L1292)。
- `getRotationYaw()` → `float`；[绑定实现 L1290](../../../../src/modules/scene/Scene.cpp#L1290)。
- `getScaleX()` → `float`；[绑定实现 L1295](../../../../src/modules/scene/Scene.cpp#L1295)。
- `getScaleY()` → `float`；[绑定实现 L1296](../../../../src/modules/scene/Scene.cpp#L1296)。
- `getScaleZ()` → `float`；[绑定实现 L1297](../../../../src/modules/scene/Scene.cpp#L1297)。

## 接收者见绑定源码

- `addChildAt(hostName: string, parentId: string, childId: string)` → `bool`；[绑定实现 L1365](../../../../src/modules/scene/Scene.cpp#L1365)。
- `addNodeTagAt(hostName: string, nodeId: string, tag: string)` → `bool`；[绑定实现 L1370](../../../../src/modules/scene/Scene.cpp#L1370)。
- `bindOwner(ownerId: int)` → `void`；[绑定实现 L1325](../../../../src/modules/scene/Scene.cpp#L1325)。
- `collectChildIds(parentId: string)` → `string`；[绑定实现 L1438](../../../../src/modules/scene/Scene.cpp#L1438)。
- `collectFrustumIdsAt(hostName: string, cam: Camera3D, viewW: float, viewH: float)` → `string`；[绑定实现 L1390](../../../../src/modules/scene/Scene.cpp#L1390)。
- `collectIdsByName(name: string)` → `string`；[绑定实现 L1436](../../../../src/modules/scene/Scene.cpp#L1436)。
- `collectIdsByTagAt(hostName: string, tag: string)` → `string`；[绑定实现 L1374](../../../../src/modules/scene/Scene.cpp#L1374)。
- `collectIdsFrom(id: string)` → `string`；[绑定实现 L1435](../../../../src/modules/scene/Scene.cpp#L1435)。
- `collectIdsVisible(visible: bool)` → `string`；[绑定实现 L1437](../../../../src/modules/scene/Scene.cpp#L1437)。
- `currentHostName()` → `string`；[绑定实现 L1328](../../../../src/modules/scene/Scene.cpp#L1328)。
- `findIdByName(name: string)` → `string`；[绑定实现 L1429](../../../../src/modules/scene/Scene.cpp#L1429)。
- `findIdByPath(path: string)` → `string`；[绑定实现 L1430](../../../../src/modules/scene/Scene.cpp#L1430)。
- `forEachEntity(hostName: string, nodeId: string, cb: dynamic)` → `dynamic`；[绑定实现 L1415](../../../../src/modules/scene/Scene.cpp#L1415)。
- `getName()` → `string`；[绑定实现 L1323](../../../../src/modules/scene/Scene.cpp#L1323)。
- `getNodeBoundsAt(hostName: string, nodeId: string)` → `Array<dynamic>`；[绑定实现 L1385](../../../../src/modules/scene/Scene.cpp#L1385)。
- `getNodeCount()` → `int`；[绑定实现 L1424](../../../../src/modules/scene/Scene.cpp#L1424)。
- `getNodeLayerAt(hostName: string, nodeId: string)` → `int`；[绑定实现 L1376](../../../../src/modules/scene/Scene.cpp#L1376)。
- `getNodePath(id: string)` → `string`；[绑定实现 L1431](../../../../src/modules/scene/Scene.cpp#L1431)。
- `getNodePositionAt(hostName: string, nodeId: string)` → `Array<dynamic>`；[绑定实现 L1354](../../../../src/modules/scene/Scene.cpp#L1354)。
- `getNodeQuaternionAt(hostName: string, nodeId: string)` → `Array<dynamic>`；[绑定实现 L1368](../../../../src/modules/scene/Scene.cpp#L1368)。
- `getNodeRefByPathAt(hostName: string, path: string)` → `SceneNodeRef`；[绑定实现 L1421](../../../../src/modules/scene/Scene.cpp#L1421)。
- `getNodeRotationAt(hostName: string, nodeId: string)` → `Array<dynamic>`；[绑定实现 L1355](../../../../src/modules/scene/Scene.cpp#L1355)。
- `getNodeScaleAt(hostName: string, nodeId: string)` → `Array<dynamic>`；[绑定实现 L1356](../../../../src/modules/scene/Scene.cpp#L1356)。
- `getNodeTagsAt(hostName: string, nodeId: string)` → `string`；[绑定实现 L1373](../../../../src/modules/scene/Scene.cpp#L1373)。
- `getNodeVisibleAt(hostName: string, nodeId: string)` → `bool`；[绑定实现 L1357](../../../../src/modules/scene/Scene.cpp#L1357)。
- `getNodeWorldPositionAt(hostName: string, nodeId: string)` → `Array<dynamic>`；[绑定实现 L1358](../../../../src/modules/scene/Scene.cpp#L1358)。
- `getNodeWorldRotationAt(hostName: string, nodeId: string)` → `Array<dynamic>`；[绑定实现 L1359](../../../../src/modules/scene/Scene.cpp#L1359)。
- `getNodeWorldScaleAt(hostName: string, nodeId: string)` → `Array<dynamic>`；[绑定实现 L1360](../../../../src/modules/scene/Scene.cpp#L1360)。
- `getRootId()` → `string`；[绑定实现 L1425](../../../../src/modules/scene/Scene.cpp#L1425)。
- `hasNodeBoundsAt(hostName: string, nodeId: string)` → `bool`；[绑定实现 L1384](../../../../src/modules/scene/Scene.cpp#L1384)。
- `hasNodeTagAt(hostName: string, nodeId: string, tag: string)` → `bool`；[绑定实现 L1372](../../../../src/modules/scene/Scene.cpp#L1372)。
- `isAncestor(ancestorId: string, nodeId: string)` → `bool`；[绑定实现 L1432](../../../../src/modules/scene/Scene.cpp#L1432)。
- `isDescendant(nodeId: string, ancestorId: string)` → `bool`；[绑定实现 L1433](../../../../src/modules/scene/Scene.cpp#L1433)。
- `linkAudio3DAt(hostName: string, nodeId: string, s: Source)` → `bool`；[绑定实现 L1346](../../../../src/modules/scene/Scene.cpp#L1346)。
- `linkCamera3DAt(hostName: string, nodeId: string, c: Camera3D)` → `bool`；[绑定实现 L1345](../../../../src/modules/scene/Scene.cpp#L1345)。
- `linkCountAt(hostName: string, nodeId: string)` → `int`；[绑定实现 L1349](../../../../src/modules/scene/Scene.cpp#L1349)。
- `linkPhysics2DAt(hostName: string, nodeId: string, b: Body, mode: string)` → `bool`；[绑定实现 L1343](../../../../src/modules/scene/Scene.cpp#L1343)。
- `linkPhysics3DAt(hostName: string, nodeId: string, b: Body3D, mode: string)` → `bool`；[绑定实现 L1344](../../../../src/modules/scene/Scene.cpp#L1344)。
- `linkRenderable2DAt(hostName: string, nodeId: string, r: Sprite2D)` → `bool`；[绑定实现 L1341](../../../../src/modules/scene/Scene.cpp#L1341)。
- `linkRenderable3DAt(hostName: string, nodeId: string, r: Renderable3D)` → `bool`；[绑定实现 L1342](../../../../src/modules/scene/Scene.cpp#L1342)。
- `localToWorldAt(hostName: string, nodeId: string, x: float, y: float, z: float)` → `Array<dynamic>`；[绑定实现 L1361](../../../../src/modules/scene/Scene.cpp#L1361)。
- `nodeIdFromSpatialIdAt(hostName: string, index: int)` → `string`；[绑定实现 L1397](../../../../src/modules/scene/Scene.cpp#L1397)。
- `pickRayAt(hostName: string, ox: float, oy: float, oz: float, dx: float, dy: float, dz: float)` → `string`；[绑定实现 L1388](../../../../src/modules/scene/Scene.cpp#L1388)。
- `pickScreenAt(hostName: string, cam: Camera3D, screenX: float, screenY: float, viewW: float, viewH: float)` → `string`；[绑定实现 L1389](../../../../src/modules/scene/Scene.cpp#L1389)。
- `remountBuildAs(name: string)` → `bool`；[绑定实现 L1454](../../../../src/modules/scene/Scene.cpp#L1454)。
- `removeChildAt(hostName: string, parentId: string, childId: string)` → `bool`；[绑定实现 L1366](../../../../src/modules/scene/Scene.cpp#L1366)。
- `removeNodeAt(hostName: string, nodeId: string)` → `bool`；[绑定实现 L1364](../../../../src/modules/scene/Scene.cpp#L1364)。
- `removeNodeTagAt(hostName: string, nodeId: string, tag: string)` → `bool`；[绑定实现 L1371](../../../../src/modules/scene/Scene.cpp#L1371)。
- `rootEntity(hostName: string, nodeId: string, instance: dynamic)` → `dynamic`；[绑定实现 L1402](../../../../src/modules/scene/Scene.cpp#L1402)。
- `setBuildPosition(x: float, y: float, z: float)` → `void`；[绑定实现 L1447](../../../../src/modules/scene/Scene.cpp#L1447)。
- `setBuildRotation(yaw: float, pitch: float, roll: float)` → `void`；[绑定实现 L1448](../../../../src/modules/scene/Scene.cpp#L1448)。
- `setBuildScale(sx: float, sy: float, sz: float)` → `void`；[绑定实现 L1449](../../../../src/modules/scene/Scene.cpp#L1449)。
- `setBuildVisible(visible: bool)` → `void`；[绑定实现 L1451](../../../../src/modules/scene/Scene.cpp#L1451)。
- `setHostLayer(layer: int)` → `void`；[绑定实现 L1327](../../../../src/modules/scene/Scene.cpp#L1327)。
- `setHostVisible(visible: bool)` → `void`；[绑定实现 L1326](../../../../src/modules/scene/Scene.cpp#L1326)。
- `setNodeBoundsAt(hostName: string, nodeId: string, minX: float, minY: float, minZ: float, maxX: float, maxY: float, maxZ: float)` → `bool`；[绑定实现 L1383](../../../../src/modules/scene/Scene.cpp#L1383)。
- `setNodeEventHandlerAt(hostName: string, cb: dynamic)` → `dynamic`；[绑定实现 L1377](../../../../src/modules/scene/Scene.cpp#L1377)。
- `setNodeLayerAt(hostName: string, nodeId: string, layer: int)` → `bool`；[绑定实现 L1375](../../../../src/modules/scene/Scene.cpp#L1375)。
- `setNodeLookAtAt(hostName: string, nodeId: string, tx: float, ty: float, tz: float)` → `bool`；[绑定实现 L1369](../../../../src/modules/scene/Scene.cpp#L1369)。
- `setNodeParentAt(hostName: string, childId: string, parentId: string)` → `bool`；[绑定实现 L1363](../../../../src/modules/scene/Scene.cpp#L1363)。
- `setNodeQuaternionAt(hostName: string, nodeId: string, qx: float, qy: float, qz: float, qw: float)` → `bool`；[绑定实现 L1367](../../../../src/modules/scene/Scene.cpp#L1367)。
- `setNodeRotation(id: string, yaw: float, pitch: float, roll: float)` → `bool`；[绑定实现 L1333](../../../../src/modules/scene/Scene.cpp#L1333)。
- `setNodeScale(id: string, sx: float, sy: float, sz: float)` → `bool`；[绑定实现 L1334](../../../../src/modules/scene/Scene.cpp#L1334)。
- `setNodeVisible(id: string, visible: bool)` → `bool`；[绑定实现 L1335](../../../../src/modules/scene/Scene.cpp#L1335)。
- `syncSpatialIndexAt(hostName: string, ot: Octree)` → `bool`；[绑定实现 L1396](../../../../src/modules/scene/Scene.cpp#L1396)。
- `unlinkNodeAt(hostName: string, nodeId: string)` → `bool`；[绑定实现 L1347](../../../../src/modules/scene/Scene.cpp#L1347)。
- `unlinkNodeKindAt(hostName: string, nodeId: string, kind: string)` → `bool`；[绑定实现 L1348](../../../../src/modules/scene/Scene.cpp#L1348)。
- `unrootEntityAt(hostName: string, nodeId: string, index: int)` → `bool`；[绑定实现 L1407](../../../../src/modules/scene/Scene.cpp#L1407)。
- `updateScripts(dt: float)` → `void`；[绑定实现 L1331](../../../../src/modules/scene/Scene.cpp#L1331)。
- `walkBreadthFirstIds()` → `string`；[绑定实现 L1440](../../../../src/modules/scene/Scene.cpp#L1440)。
- `walkDepthFirstIds()` → `string`；[绑定实现 L1439](../../../../src/modules/scene/Scene.cpp#L1439)。
- `worldToLocalAt(hostName: string, nodeId: string, x: float, y: float, z: float)` → `Array<dynamic>`；[绑定实现 L1362](../../../../src/modules/scene/Scene.cpp#L1362)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
