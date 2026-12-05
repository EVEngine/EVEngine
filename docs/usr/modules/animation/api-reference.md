# animation：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## AnimClip

- `getSampleRate()` → `float`；[绑定实现 L140](../../../../src/modules/animation/AnimationClipBindings.cpp#L140)。

## AnimLattice

- `bindModel(model: ModelData, meshIndex: int)` → `void`；[绑定实现 L915](../../../../src/modules/animation/Animation.cpp#L915)。
- `bindPositionsFromArray(arr: Array<dynamic>)` → `void`；[绑定实现 L916](../../../../src/modules/animation/Animation.cpp#L916)。
- `clearBind()` → `void`；[绑定实现 L918](../../../../src/modules/animation/Animation.cpp#L918)。
- `getDeformedNormals()` → `Array<dynamic>`；[绑定实现 L939](../../../../src/modules/animation/Animation.cpp#L939)。
- `getDeformedPositionX(vertexIndex: int)` → `float`；[绑定实现 L935](../../../../src/modules/animation/Animation.cpp#L935)。
- `getDeformedPositionY(vertexIndex: int)` → `float`；[绑定实现 L936](../../../../src/modules/animation/Animation.cpp#L936)。
- `getDeformedPositionZ(vertexIndex: int)` → `float`；[绑定实现 L937](../../../../src/modules/animation/Animation.cpp#L937)。
- `getDeformedPositions()` → `Array<dynamic>`；[绑定实现 L938](../../../../src/modules/animation/Animation.cpp#L938)。
- `getPointOffsetX(ix: int, iy: int, iz: int)` → `float`；[绑定实现 L912](../../../../src/modules/animation/Animation.cpp#L912)。
- `getPointOffsetY(ix: int, iy: int, iz: int)` → `float`；[绑定实现 L913](../../../../src/modules/animation/Animation.cpp#L913)。
- `getPointOffsetZ(ix: int, iy: int, iz: int)` → `float`；[绑定实现 L914](../../../../src/modules/animation/Animation.cpp#L914)。
- `getPointScaleX(ix: int, iy: int, iz: int)` → `float`；[绑定实现 L909](../../../../src/modules/animation/Animation.cpp#L909)。
- `getPointScaleY(ix: int, iy: int, iz: int)` → `float`；[绑定实现 L910](../../../../src/modules/animation/Animation.cpp#L910)。
- `getPointScaleZ(ix: int, iy: int, iz: int)` → `float`；[绑定实现 L911](../../../../src/modules/animation/Animation.cpp#L911)。
- `hasDeformedNormals()` → `bool`；[绑定实现 L934](../../../../src/modules/animation/Animation.cpp#L934)。
- `hasDeformedPositions()` → `bool`；[绑定实现 L933](../../../../src/modules/animation/Animation.cpp#L933)。
- `updateDeformedNormalsFromArray(posArr: Array<dynamic>, nrmArr: Array<dynamic>)` → `bool`；[绑定实现 L929](../../../../src/modules/animation/Animation.cpp#L929)。
- `updateDeformedPositions(inPosXYZ: Array<dynamic>)` → `bool`；[绑定实现 L923](../../../../src/modules/animation/Animation.cpp#L923)。
- `updateDeformedPositionsFromArray(arr: Array<dynamic>)` → `bool`；[绑定实现 L926](../../../../src/modules/animation/Animation.cpp#L926)。

## AnimPlayer

- `getTime()` → `float`；[绑定实现 L51](../../../../src/modules/animation/AnimationPlayerBindings.cpp#L51)。
- `isPlaying()` → `bool`；[绑定实现 L54](../../../../src/modules/animation/AnimationPlayerBindings.cpp#L54)。

## AnimPose

- `getLocalPositionX(boneIndex: int)` → `float`；[绑定实现 L800](../../../../src/modules/animation/Animation.cpp#L800)。
- `getLocalPositionY(boneIndex: int)` → `float`；[绑定实现 L801](../../../../src/modules/animation/Animation.cpp#L801)。
- `getLocalPositionZ(boneIndex: int)` → `float`；[绑定实现 L802](../../../../src/modules/animation/Animation.cpp#L802)。
- `getLocalRotationW(boneIndex: int)` → `float`；[绑定实现 L806](../../../../src/modules/animation/Animation.cpp#L806)。
- `getLocalRotationX(boneIndex: int)` → `float`；[绑定实现 L803](../../../../src/modules/animation/Animation.cpp#L803)。
- `getLocalRotationY(boneIndex: int)` → `float`；[绑定实现 L804](../../../../src/modules/animation/Animation.cpp#L804)。
- `getLocalRotationZ(boneIndex: int)` → `float`；[绑定实现 L805](../../../../src/modules/animation/Animation.cpp#L805)。
- `getLocalScaleX(boneIndex: int)` → `float`；[绑定实现 L807](../../../../src/modules/animation/Animation.cpp#L807)。
- `getLocalScaleY(boneIndex: int)` → `float`；[绑定实现 L808](../../../../src/modules/animation/Animation.cpp#L808)。
- `getLocalScaleZ(boneIndex: int)` → `float`；[绑定实现 L809](../../../../src/modules/animation/Animation.cpp#L809)。
- `setLocalRotation(boneIndex: int, x: float, y: float, z: float, w: float)` → `void`；[绑定实现 L798](../../../../src/modules/animation/Animation.cpp#L798)。
- `setLocalScale(boneIndex: int, x: float, y: float, z: float)` → `void`；[绑定实现 L799](../../../../src/modules/animation/Animation.cpp#L799)。

## AnimSkin

- `getInfluenceCount()` → `int`；[绑定实现 L859](../../../../src/modules/animation/Animation.cpp#L859)。
- `getSkinnedPositionY(vertexIndex: int)` → `float`；[绑定实现 L876](../../../../src/modules/animation/Animation.cpp#L876)。
- `getSkinnedPositionZ(vertexIndex: int)` → `float`；[绑定实现 L877](../../../../src/modules/animation/Animation.cpp#L877)。

## AnimStateMachine

- `getBool(name: string)` → `bool`；[绑定实现 L1061](../../../../src/modules/animation/Animation.cpp#L1061)。
- `getCurrentState()` → `string`；[绑定实现 L1050](../../../../src/modules/animation/Animation.cpp#L1050)。
- `getFloat(name: string)` → `float`；[绑定实现 L1059](../../../../src/modules/animation/Animation.cpp#L1059)。
- `getStateCount()` → `int`；[绑定实现 L1051](../../../../src/modules/animation/Animation.cpp#L1051)。
- `getStateTime()` → `float`；[绑定实现 L1065](../../../../src/modules/animation/Animation.cpp#L1065)。
- `hasState(name: string)` → `bool`；[绑定实现 L1049](../../../../src/modules/animation/Animation.cpp#L1049)。
- `isBlending()` → `bool`；[绑定实现 L1066](../../../../src/modules/animation/Animation.cpp#L1066)。
- `resetTrigger(name: string)` → `void`；[绑定实现 L1063](../../../../src/modules/animation/Animation.cpp#L1063)。
- `setHasExitTime(transitionId: int, enabled: bool)` → `void`；[绑定实现 L1057](../../../../src/modules/animation/Animation.cpp#L1057)。

## AnimTrail

- `getColorA()` → `float`；[绑定实现 L1197](../../../../src/modules/animation/Animation.cpp#L1197)。
- `getColorB()` → `float`；[绑定实现 L1196](../../../../src/modules/animation/Animation.cpp#L1196)。
- `getColorG()` → `float`；[绑定实现 L1195](../../../../src/modules/animation/Animation.cpp#L1195)。
- `getColorR()` → `float`；[绑定实现 L1194](../../../../src/modules/animation/Animation.cpp#L1194)。
- `getDrawOffsetX()` → `float`；[绑定实现 L1206](../../../../src/modules/animation/Animation.cpp#L1206)。
- `getDrawOffsetY()` → `float`；[绑定实现 L1207](../../../../src/modules/animation/Animation.cpp#L1207)。
- `getDrawScaleX()` → `float`；[绑定实现 L1203](../../../../src/modules/animation/Animation.cpp#L1203)。
- `getDrawScaleY()` → `float`；[绑定实现 L1204](../../../../src/modules/animation/Animation.cpp#L1204)。
- `getPointX(index: int)` → `float`；[绑定实现 L1215](../../../../src/modules/animation/Animation.cpp#L1215)。
- `getPointY(index: int)` → `float`；[绑定实现 L1216](../../../../src/modules/animation/Animation.cpp#L1216)。
- `getPointZ(index: int)` → `float`；[绑定实现 L1217](../../../../src/modules/animation/Animation.cpp#L1217)。

## DynamicBoneSolver

- `setColliderCenter(index: int, x: float, y: float, z: float)` → `void`；[绑定实现 L1156](../../../../src/modules/animation/Animation.cpp#L1156)。

## MotionDatabase

- `getClipCount()` → `int`；[绑定实现 L42](../../../../src/modules/animation/AnimationMotionBindings.cpp#L42)。
- `getFeatureBone(index: int)` → `int`；[绑定实现 L50](../../../../src/modules/animation/AnimationMotionBindings.cpp#L50)。
- `getFeatureBoneCount()` → `int`；[绑定实现 L49](../../../../src/modules/animation/AnimationMotionBindings.cpp#L49)。
- `getFrameClipIndex(frameIndex: int)` → `int`；[绑定实现 L48](../../../../src/modules/animation/AnimationMotionBindings.cpp#L48)。
- `getFrameTime(frameIndex: int)` → `float`；[绑定实现 L47](../../../../src/modules/animation/AnimationMotionBindings.cpp#L47)。
- `isBaked()` → `bool`；[绑定实现 L44](../../../../src/modules/animation/AnimationMotionBindings.cpp#L44)。

## MotionMatcher

- `getBlendTime()` → `float`；[绑定实现 L155](../../../../src/modules/animation/AnimationMotionBindings.cpp#L155)。
- `getDesiredVelocityX()` → `float`；[绑定实现 L148](../../../../src/modules/animation/AnimationMotionBindings.cpp#L148)。
- `getDesiredVelocityZ()` → `float`；[绑定实现 L149](../../../../src/modules/animation/AnimationMotionBindings.cpp#L149)。
- `getDesiredYaw()` → `float`；[绑定实现 L151](../../../../src/modules/animation/AnimationMotionBindings.cpp#L151)。
- `getIgnoreRadius()` → `int`；[绑定实现 L169](../../../../src/modules/animation/AnimationMotionBindings.cpp#L169)。
- `getLastSearchCost()` → `float`；[绑定实现 L177](../../../../src/modules/animation/AnimationMotionBindings.cpp#L177)。
- `getMatchedFrame()` → `int`；[绑定实现 L174](../../../../src/modules/animation/AnimationMotionBindings.cpp#L174)。
- `getMatchedTime()` → `float`；[绑定实现 L176](../../../../src/modules/animation/AnimationMotionBindings.cpp#L176)。
- `getPoseWeight()` → `float`；[绑定实现 L165](../../../../src/modules/animation/AnimationMotionBindings.cpp#L165)。
- `getSearchInterval()` → `float`；[绑定实现 L153](../../../../src/modules/animation/AnimationMotionBindings.cpp#L153)。
- `getTrajectoryWeight()` → `float`；[绑定实现 L163](../../../../src/modules/animation/AnimationMotionBindings.cpp#L163)。
- `getVelocityWeight()` → `float`；[绑定实现 L167](../../../../src/modules/animation/AnimationMotionBindings.cpp#L167)。
- `setPoseWeight(w: float)` → `void`；[绑定实现 L164](../../../../src/modules/animation/AnimationMotionBindings.cpp#L164)。
- `setTrajectoryWeight(w: float)` → `void`；[绑定实现 L162](../../../../src/modules/animation/AnimationMotionBindings.cpp#L162)。
- `setVelocityWeight(w: float)` → `void`；[绑定实现 L166](../../../../src/modules/animation/AnimationMotionBindings.cpp#L166)。

## SpineAnim

- `getAtlas()` → `SpineAtlas`；[绑定实现 L1384](../../../../src/modules/animation/Animation.cpp#L1384)。
- `getDrawSlotHeight(index: int)` → `float`；[绑定实现 L1422](../../../../src/modules/animation/Animation.cpp#L1422)。
- `getDrawSlotRegion(index: int)` → `string`；[绑定实现 L1424](../../../../src/modules/animation/Animation.cpp#L1424)。
- `getDrawSlotRotation(index: int)` → `float`；[绑定实现 L1423](../../../../src/modules/animation/Animation.cpp#L1423)。
- `getDrawSlotWidth(index: int)` → `float`；[绑定实现 L1421](../../../../src/modules/animation/Animation.cpp#L1421)。
- `getDrawSlotY(index: int)` → `float`；[绑定实现 L1420](../../../../src/modules/animation/Animation.cpp#L1420)。
- `getFlipY()` → `bool`；[绑定实现 L1399](../../../../src/modules/animation/Animation.cpp#L1399)。
- `getPageTexture(pageIndex: int)` → `Texture`；[绑定实现 L1387](../../../../src/modules/animation/Animation.cpp#L1387)。
- `getScaleX()` → `float`；[绑定实现 L1404](../../../../src/modules/animation/Animation.cpp#L1404)。
- `getScaleY()` → `float`；[绑定实现 L1405](../../../../src/modules/animation/Animation.cpp#L1405)。
- `getTime()` → `float`；[绑定实现 L1395](../../../../src/modules/animation/Animation.cpp#L1395)。
- `isPlaying()` → `bool`；[绑定实现 L1409](../../../../src/modules/animation/Animation.cpp#L1409)。

## SpineAtlas

- `getPageCount()` → `int`；[绑定实现 L1320](../../../../src/modules/animation/Animation.cpp#L1320)。
- `getPageHeight(pageIndex: int)` → `int`；[绑定实现 L1323](../../../../src/modules/animation/Animation.cpp#L1323)。
- `getPageName(pageIndex: int)` → `string`；[绑定实现 L1321](../../../../src/modules/animation/Animation.cpp#L1321)。
- `getPageWidth(pageIndex: int)` → `int`；[绑定实现 L1322](../../../../src/modules/animation/Animation.cpp#L1322)。
- `getRegionCount()` → `int`；[绑定实现 L1324](../../../../src/modules/animation/Animation.cpp#L1324)。
- `getRegionHeight(index: int)` → `int`；[绑定实现 L1331](../../../../src/modules/animation/Animation.cpp#L1331)。
- `getRegionName(index: int)` → `string`；[绑定实现 L1326](../../../../src/modules/animation/Animation.cpp#L1326)。
- `getRegionPage(index: int)` → `int`；[绑定实现 L1327](../../../../src/modules/animation/Animation.cpp#L1327)。
- `getRegionRotate(index: int)` → `bool`；[绑定实现 L1332](../../../../src/modules/animation/Animation.cpp#L1332)。
- `getRegionWidth(index: int)` → `int`；[绑定实现 L1330](../../../../src/modules/animation/Animation.cpp#L1330)。
- `getRegionX(index: int)` → `int`；[绑定实现 L1328](../../../../src/modules/animation/Animation.cpp#L1328)。
- `getRegionY(index: int)` → `int`；[绑定实现 L1329](../../../../src/modules/animation/Animation.cpp#L1329)。

## SpineSkeleton

- `getBoneWorldRotation(index: int)` → `float`；[绑定实现 L1375](../../../../src/modules/animation/Animation.cpp#L1375)。
- `getBoneWorldX(index: int)` → `float`；[绑定实现 L1373](../../../../src/modules/animation/Animation.cpp#L1373)。
- `getBoneWorldY(index: int)` → `float`；[绑定实现 L1374](../../../../src/modules/animation/Animation.cpp#L1374)。
- `getData()` → `SpineSkeletonData`；[绑定实现 L1367](../../../../src/modules/animation/Animation.cpp#L1367)。
- `setSlotAttachmentName(slotIndex: int, name: string)` → `void`；[绑定实现 L1378](../../../../src/modules/animation/Animation.cpp#L1378)。

## SpineSkeletonData

- `findSkin(name: string)` → `int`；[绑定实现 L1357](../../../../src/modules/animation/Animation.cpp#L1357)。
- `getAnimationCount()` → `int`；[绑定实现 L1359](../../../../src/modules/animation/Animation.cpp#L1359)。
- `getAnimationName(index: int)` → `string`；[绑定实现 L1361](../../../../src/modules/animation/Animation.cpp#L1361)。
- `getBoneParent(index: int)` → `int`；[绑定实现 L1351](../../../../src/modules/animation/Animation.cpp#L1351)。
- `getSkinCount()` → `int`；[绑定实现 L1356](../../../../src/modules/animation/Animation.cpp#L1356)。
- `getSkinName(index: int)` → `string`；[绑定实现 L1358](../../../../src/modules/animation/Animation.cpp#L1358)。
- `getSlotBone(index: int)` → `int`；[绑定实现 L1355](../../../../src/modules/animation/Animation.cpp#L1355)。
- `getSlotName(index: int)` → `string`；[绑定实现 L1354](../../../../src/modules/animation/Animation.cpp#L1354)。
- `getSpineVersion()` → `string`；[绑定实现 L1347](../../../../src/modules/animation/Animation.cpp#L1347)。

## SpriteAnim

- `getBoundQuad()` → `Quad`；[绑定实现 L1303](../../../../src/modules/animation/Animation.cpp#L1303)。
- `getClipFrame()` → `int`；[绑定实现 L1299](../../../../src/modules/animation/Animation.cpp#L1299)。
- `getTime()` → `float`；[绑定实现 L1289](../../../../src/modules/animation/Animation.cpp#L1289)。
- `isPlaying()` → `bool`；[绑定实现 L1292](../../../../src/modules/animation/Animation.cpp#L1292)。
- `unbindQuad()` → `void`；[绑定实现 L1302](../../../../src/modules/animation/Animation.cpp#L1302)。

## SpriteClip

- `getFrameDuration(index: int)` → `float`；[绑定实现 L1260](../../../../src/modules/animation/Animation.cpp#L1260)。

## 接收者见绑定源码

- `newLatticeFromModel(model: ModelData, meshIndex: int, divX: int, divY: int, divZ: int)` → `AnimLattice`；[绑定实现 L36](../../../../src/modules/animation/AnimationModelImport.cpp#L36)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
