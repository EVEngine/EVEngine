# animation：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## AnimClip

- `getSampleRate()` → `float`；[绑定实现 L140](../../../../src/modules/animation/AnimationClipBindings.cpp#L140)。

## AnimLattice

- `bindModel(model: ModelData, meshIndex: int)` → `void`；[绑定实现 L919](../../../../src/modules/animation/Animation.cpp#L919)。
- `bindPositionsFromArray(arr: Array<dynamic>)` → `void`；[绑定实现 L921](../../../../src/modules/animation/Animation.cpp#L921)。
- `clearBind()` → `void`；[绑定实现 L923](../../../../src/modules/animation/Animation.cpp#L923)。
- `getDeformedNormals()` → `Array<dynamic>`；[绑定实现 L944](../../../../src/modules/animation/Animation.cpp#L944)。
- `getDeformedPositionX(vertexIndex: int)` → `float`；[绑定实现 L940](../../../../src/modules/animation/Animation.cpp#L940)。
- `getDeformedPositionY(vertexIndex: int)` → `float`；[绑定实现 L941](../../../../src/modules/animation/Animation.cpp#L941)。
- `getDeformedPositionZ(vertexIndex: int)` → `float`；[绑定实现 L942](../../../../src/modules/animation/Animation.cpp#L942)。
- `getDeformedPositions()` → `Array<dynamic>`；[绑定实现 L943](../../../../src/modules/animation/Animation.cpp#L943)。
- `getPointOffsetX(ix: int, iy: int, iz: int)` → `float`；[绑定实现 L915](../../../../src/modules/animation/Animation.cpp#L915)。
- `getPointOffsetY(ix: int, iy: int, iz: int)` → `float`；[绑定实现 L916](../../../../src/modules/animation/Animation.cpp#L916)。
- `getPointOffsetZ(ix: int, iy: int, iz: int)` → `float`；[绑定实现 L917](../../../../src/modules/animation/Animation.cpp#L917)。
- `getPointScaleX(ix: int, iy: int, iz: int)` → `float`；[绑定实现 L912](../../../../src/modules/animation/Animation.cpp#L912)。
- `getPointScaleY(ix: int, iy: int, iz: int)` → `float`；[绑定实现 L913](../../../../src/modules/animation/Animation.cpp#L913)。
- `getPointScaleZ(ix: int, iy: int, iz: int)` → `float`；[绑定实现 L914](../../../../src/modules/animation/Animation.cpp#L914)。
- `hasDeformedNormals()` → `bool`；[绑定实现 L939](../../../../src/modules/animation/Animation.cpp#L939)。
- `hasDeformedPositions()` → `bool`；[绑定实现 L938](../../../../src/modules/animation/Animation.cpp#L938)。
- `updateDeformedNormalsFromArray(posArr: Array<dynamic>, nrmArr: Array<dynamic>)` → `bool`；[绑定实现 L934](../../../../src/modules/animation/Animation.cpp#L934)。
- `updateDeformedPositions(inPosXYZ: Array<dynamic>)` → `bool`；[绑定实现 L928](../../../../src/modules/animation/Animation.cpp#L928)。
- `updateDeformedPositionsFromArray(arr: Array<dynamic>)` → `bool`；[绑定实现 L931](../../../../src/modules/animation/Animation.cpp#L931)。

## AnimPlayer

- `getTime()` → `float`；[绑定实现 L64](../../../../src/modules/animation/AnimationPlayerBindings.cpp#L64)。
- `isPlaying()` → `bool`；[绑定实现 L67](../../../../src/modules/animation/AnimationPlayerBindings.cpp#L67)。

## AnimPose

- `getLocalPositionX(boneIndex: int)` → `float`；[绑定实现 L802](../../../../src/modules/animation/Animation.cpp#L802)。
- `getLocalPositionY(boneIndex: int)` → `float`；[绑定实现 L803](../../../../src/modules/animation/Animation.cpp#L803)。
- `getLocalPositionZ(boneIndex: int)` → `float`；[绑定实现 L804](../../../../src/modules/animation/Animation.cpp#L804)。
- `getLocalRotationW(boneIndex: int)` → `float`；[绑定实现 L808](../../../../src/modules/animation/Animation.cpp#L808)。
- `getLocalRotationX(boneIndex: int)` → `float`；[绑定实现 L805](../../../../src/modules/animation/Animation.cpp#L805)。
- `getLocalRotationY(boneIndex: int)` → `float`；[绑定实现 L806](../../../../src/modules/animation/Animation.cpp#L806)。
- `getLocalRotationZ(boneIndex: int)` → `float`；[绑定实现 L807](../../../../src/modules/animation/Animation.cpp#L807)。
- `getLocalScaleX(boneIndex: int)` → `float`；[绑定实现 L809](../../../../src/modules/animation/Animation.cpp#L809)。
- `getLocalScaleY(boneIndex: int)` → `float`；[绑定实现 L810](../../../../src/modules/animation/Animation.cpp#L810)。
- `getLocalScaleZ(boneIndex: int)` → `float`；[绑定实现 L811](../../../../src/modules/animation/Animation.cpp#L811)。
- `setLocalRotation(boneIndex: int, x: float, y: float, z: float, w: float)` → `void`；[绑定实现 L800](../../../../src/modules/animation/Animation.cpp#L800)。
- `setLocalScale(boneIndex: int, x: float, y: float, z: float)` → `void`；[绑定实现 L801](../../../../src/modules/animation/Animation.cpp#L801)。

## AnimSkin

- `getInfluenceCount()` → `int`；[绑定实现 L862](../../../../src/modules/animation/Animation.cpp#L862)。
- `getSkinnedPositionY(vertexIndex: int)` → `float`；[绑定实现 L879](../../../../src/modules/animation/Animation.cpp#L879)。
- `getSkinnedPositionZ(vertexIndex: int)` → `float`；[绑定实现 L880](../../../../src/modules/animation/Animation.cpp#L880)。

## AnimStateMachine

- `getBool(name: string)` → `bool`；[绑定实现 L1035](../../../../src/modules/animation/Animation.cpp#L1035)。
- `getCurrentState()` → `string`；[绑定实现 L1024](../../../../src/modules/animation/Animation.cpp#L1024)。
- `getFloat(name: string)` → `float`；[绑定实现 L1033](../../../../src/modules/animation/Animation.cpp#L1033)。
- `getStateCount()` → `int`；[绑定实现 L1025](../../../../src/modules/animation/Animation.cpp#L1025)。
- `getStateTime()` → `float`；[绑定实现 L1039](../../../../src/modules/animation/Animation.cpp#L1039)。
- `hasState(name: string)` → `bool`；[绑定实现 L1020](../../../../src/modules/animation/Animation.cpp#L1020)。
- `isBlending()` → `bool`；[绑定实现 L1040](../../../../src/modules/animation/Animation.cpp#L1040)。
- `resetTrigger(name: string)` → `void`；[绑定实现 L1037](../../../../src/modules/animation/Animation.cpp#L1037)。
- `setHasExitTime(transitionId: int, enabled: bool)` → `void`；[绑定实现 L1031](../../../../src/modules/animation/Animation.cpp#L1031)。

## AnimTrail

- `getColorA()` → `float`；[绑定实现 L1171](../../../../src/modules/animation/Animation.cpp#L1171)。
- `getColorB()` → `float`；[绑定实现 L1170](../../../../src/modules/animation/Animation.cpp#L1170)。
- `getColorG()` → `float`；[绑定实现 L1169](../../../../src/modules/animation/Animation.cpp#L1169)。
- `getColorR()` → `float`；[绑定实现 L1168](../../../../src/modules/animation/Animation.cpp#L1168)。
- `getDrawOffsetX()` → `float`；[绑定实现 L1180](../../../../src/modules/animation/Animation.cpp#L1180)。
- `getDrawOffsetY()` → `float`；[绑定实现 L1181](../../../../src/modules/animation/Animation.cpp#L1181)。
- `getDrawScaleX()` → `float`；[绑定实现 L1177](../../../../src/modules/animation/Animation.cpp#L1177)。
- `getDrawScaleY()` → `float`；[绑定实现 L1178](../../../../src/modules/animation/Animation.cpp#L1178)。
- `getPointX(index: int)` → `float`；[绑定实现 L1189](../../../../src/modules/animation/Animation.cpp#L1189)。
- `getPointY(index: int)` → `float`；[绑定实现 L1190](../../../../src/modules/animation/Animation.cpp#L1190)。
- `getPointZ(index: int)` → `float`；[绑定实现 L1191](../../../../src/modules/animation/Animation.cpp#L1191)。

## DynamicBoneSolver

- `setColliderCenter(index: int, x: float, y: float, z: float)` → `void`；[绑定实现 L1130](../../../../src/modules/animation/Animation.cpp#L1130)。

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

- `getAtlas()` → `SpineAtlas`；[绑定实现 L1358](../../../../src/modules/animation/Animation.cpp#L1358)。
- `getDrawSlotHeight(index: int)` → `float`；[绑定实现 L1396](../../../../src/modules/animation/Animation.cpp#L1396)。
- `getDrawSlotRegion(index: int)` → `string`；[绑定实现 L1398](../../../../src/modules/animation/Animation.cpp#L1398)。
- `getDrawSlotRotation(index: int)` → `float`；[绑定实现 L1397](../../../../src/modules/animation/Animation.cpp#L1397)。
- `getDrawSlotWidth(index: int)` → `float`；[绑定实现 L1395](../../../../src/modules/animation/Animation.cpp#L1395)。
- `getDrawSlotY(index: int)` → `float`；[绑定实现 L1394](../../../../src/modules/animation/Animation.cpp#L1394)。
- `getFlipY()` → `bool`；[绑定实现 L1373](../../../../src/modules/animation/Animation.cpp#L1373)。
- `getPageTexture(pageIndex: int)` → `Texture`；[绑定实现 L1361](../../../../src/modules/animation/Animation.cpp#L1361)。
- `getScaleX()` → `float`；[绑定实现 L1378](../../../../src/modules/animation/Animation.cpp#L1378)。
- `getScaleY()` → `float`；[绑定实现 L1379](../../../../src/modules/animation/Animation.cpp#L1379)。
- `getTime()` → `float`；[绑定实现 L1369](../../../../src/modules/animation/Animation.cpp#L1369)。
- `isPlaying()` → `bool`；[绑定实现 L1383](../../../../src/modules/animation/Animation.cpp#L1383)。

## SpineAtlas

- `getPageCount()` → `int`；[绑定实现 L1294](../../../../src/modules/animation/Animation.cpp#L1294)。
- `getPageHeight(pageIndex: int)` → `int`；[绑定实现 L1297](../../../../src/modules/animation/Animation.cpp#L1297)。
- `getPageName(pageIndex: int)` → `string`；[绑定实现 L1295](../../../../src/modules/animation/Animation.cpp#L1295)。
- `getPageWidth(pageIndex: int)` → `int`；[绑定实现 L1296](../../../../src/modules/animation/Animation.cpp#L1296)。
- `getRegionCount()` → `int`；[绑定实现 L1298](../../../../src/modules/animation/Animation.cpp#L1298)。
- `getRegionHeight(index: int)` → `int`；[绑定实现 L1305](../../../../src/modules/animation/Animation.cpp#L1305)。
- `getRegionName(index: int)` → `string`；[绑定实现 L1300](../../../../src/modules/animation/Animation.cpp#L1300)。
- `getRegionPage(index: int)` → `int`；[绑定实现 L1301](../../../../src/modules/animation/Animation.cpp#L1301)。
- `getRegionRotate(index: int)` → `bool`；[绑定实现 L1306](../../../../src/modules/animation/Animation.cpp#L1306)。
- `getRegionWidth(index: int)` → `int`；[绑定实现 L1304](../../../../src/modules/animation/Animation.cpp#L1304)。
- `getRegionX(index: int)` → `int`；[绑定实现 L1302](../../../../src/modules/animation/Animation.cpp#L1302)。
- `getRegionY(index: int)` → `int`；[绑定实现 L1303](../../../../src/modules/animation/Animation.cpp#L1303)。

## SpineSkeleton

- `getBoneWorldRotation(index: int)` → `float`；[绑定实现 L1349](../../../../src/modules/animation/Animation.cpp#L1349)。
- `getBoneWorldX(index: int)` → `float`；[绑定实现 L1347](../../../../src/modules/animation/Animation.cpp#L1347)。
- `getBoneWorldY(index: int)` → `float`；[绑定实现 L1348](../../../../src/modules/animation/Animation.cpp#L1348)。
- `getData()` → `SpineSkeletonData`；[绑定实现 L1341](../../../../src/modules/animation/Animation.cpp#L1341)。
- `setSlotAttachmentName(slotIndex: int, name: string)` → `void`；[绑定实现 L1352](../../../../src/modules/animation/Animation.cpp#L1352)。

## SpineSkeletonData

- `findSkin(name: string)` → `int`；[绑定实现 L1331](../../../../src/modules/animation/Animation.cpp#L1331)。
- `getAnimationCount()` → `int`；[绑定实现 L1333](../../../../src/modules/animation/Animation.cpp#L1333)。
- `getAnimationName(index: int)` → `string`；[绑定实现 L1335](../../../../src/modules/animation/Animation.cpp#L1335)。
- `getBoneParent(index: int)` → `int`；[绑定实现 L1325](../../../../src/modules/animation/Animation.cpp#L1325)。
- `getSkinCount()` → `int`；[绑定实现 L1330](../../../../src/modules/animation/Animation.cpp#L1330)。
- `getSkinName(index: int)` → `string`；[绑定实现 L1332](../../../../src/modules/animation/Animation.cpp#L1332)。
- `getSlotBone(index: int)` → `int`；[绑定实现 L1329](../../../../src/modules/animation/Animation.cpp#L1329)。
- `getSlotName(index: int)` → `string`；[绑定实现 L1328](../../../../src/modules/animation/Animation.cpp#L1328)。
- `getSpineVersion()` → `string`；[绑定实现 L1321](../../../../src/modules/animation/Animation.cpp#L1321)。

## SpriteAnim

- `getBoundQuad()` → `Quad`；[绑定实现 L1277](../../../../src/modules/animation/Animation.cpp#L1277)。
- `getClipFrame()` → `int`；[绑定实现 L1273](../../../../src/modules/animation/Animation.cpp#L1273)。
- `getTime()` → `float`；[绑定实现 L1263](../../../../src/modules/animation/Animation.cpp#L1263)。
- `isPlaying()` → `bool`；[绑定实现 L1266](../../../../src/modules/animation/Animation.cpp#L1266)。
- `unbindQuad()` → `void`；[绑定实现 L1276](../../../../src/modules/animation/Animation.cpp#L1276)。

## SpriteClip

- `getFrameDuration(index: int)` → `float`；[绑定实现 L1234](../../../../src/modules/animation/Animation.cpp#L1234)。

## 接收者见绑定源码

- `newLatticeFromModel(model: ModelData, meshIndex: int, divX: int, divY: int, divZ: int)` → `AnimLattice`；[绑定实现 L36](../../../../src/modules/animation/AnimationModelImport.cpp#L36)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
