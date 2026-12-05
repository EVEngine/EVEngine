# animation：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## AnimClip

- `getSampleRate()` → `float`；[绑定实现 L140](../../../../src/modules/animation/AnimationClipBindings.cpp#L140)。

## AnimLattice

- `bindModel(model: ModelData, meshIndex: int)` → `void`；[绑定实现 L918](../../../../src/modules/animation/Animation.cpp#L918)。
- `bindPositionsFromArray(arr: Array<dynamic>)` → `void`；[绑定实现 L920](../../../../src/modules/animation/Animation.cpp#L920)。
- `clearBind()` → `void`；[绑定实现 L922](../../../../src/modules/animation/Animation.cpp#L922)。
- `getDeformedNormals()` → `Array<dynamic>`；[绑定实现 L943](../../../../src/modules/animation/Animation.cpp#L943)。
- `getDeformedPositionX(vertexIndex: int)` → `float`；[绑定实现 L939](../../../../src/modules/animation/Animation.cpp#L939)。
- `getDeformedPositionY(vertexIndex: int)` → `float`；[绑定实现 L940](../../../../src/modules/animation/Animation.cpp#L940)。
- `getDeformedPositionZ(vertexIndex: int)` → `float`；[绑定实现 L941](../../../../src/modules/animation/Animation.cpp#L941)。
- `getDeformedPositions()` → `Array<dynamic>`；[绑定实现 L942](../../../../src/modules/animation/Animation.cpp#L942)。
- `getPointOffsetX(ix: int, iy: int, iz: int)` → `float`；[绑定实现 L914](../../../../src/modules/animation/Animation.cpp#L914)。
- `getPointOffsetY(ix: int, iy: int, iz: int)` → `float`；[绑定实现 L915](../../../../src/modules/animation/Animation.cpp#L915)。
- `getPointOffsetZ(ix: int, iy: int, iz: int)` → `float`；[绑定实现 L916](../../../../src/modules/animation/Animation.cpp#L916)。
- `getPointScaleX(ix: int, iy: int, iz: int)` → `float`；[绑定实现 L911](../../../../src/modules/animation/Animation.cpp#L911)。
- `getPointScaleY(ix: int, iy: int, iz: int)` → `float`；[绑定实现 L912](../../../../src/modules/animation/Animation.cpp#L912)。
- `getPointScaleZ(ix: int, iy: int, iz: int)` → `float`；[绑定实现 L913](../../../../src/modules/animation/Animation.cpp#L913)。
- `hasDeformedNormals()` → `bool`；[绑定实现 L938](../../../../src/modules/animation/Animation.cpp#L938)。
- `hasDeformedPositions()` → `bool`；[绑定实现 L937](../../../../src/modules/animation/Animation.cpp#L937)。
- `updateDeformedNormalsFromArray(posArr: Array<dynamic>, nrmArr: Array<dynamic>)` → `bool`；[绑定实现 L933](../../../../src/modules/animation/Animation.cpp#L933)。
- `updateDeformedPositions(inPosXYZ: Array<dynamic>)` → `bool`；[绑定实现 L927](../../../../src/modules/animation/Animation.cpp#L927)。
- `updateDeformedPositionsFromArray(arr: Array<dynamic>)` → `bool`；[绑定实现 L930](../../../../src/modules/animation/Animation.cpp#L930)。

## AnimPlayer

- `getTime()` → `float`；[绑定实现 L64](../../../../src/modules/animation/AnimationPlayerBindings.cpp#L64)。
- `isPlaying()` → `bool`；[绑定实现 L67](../../../../src/modules/animation/AnimationPlayerBindings.cpp#L67)。

## AnimPose

- `getLocalPositionX(boneIndex: int)` → `float`；[绑定实现 L801](../../../../src/modules/animation/Animation.cpp#L801)。
- `getLocalPositionY(boneIndex: int)` → `float`；[绑定实现 L802](../../../../src/modules/animation/Animation.cpp#L802)。
- `getLocalPositionZ(boneIndex: int)` → `float`；[绑定实现 L803](../../../../src/modules/animation/Animation.cpp#L803)。
- `getLocalRotationW(boneIndex: int)` → `float`；[绑定实现 L807](../../../../src/modules/animation/Animation.cpp#L807)。
- `getLocalRotationX(boneIndex: int)` → `float`；[绑定实现 L804](../../../../src/modules/animation/Animation.cpp#L804)。
- `getLocalRotationY(boneIndex: int)` → `float`；[绑定实现 L805](../../../../src/modules/animation/Animation.cpp#L805)。
- `getLocalRotationZ(boneIndex: int)` → `float`；[绑定实现 L806](../../../../src/modules/animation/Animation.cpp#L806)。
- `getLocalScaleX(boneIndex: int)` → `float`；[绑定实现 L808](../../../../src/modules/animation/Animation.cpp#L808)。
- `getLocalScaleY(boneIndex: int)` → `float`；[绑定实现 L809](../../../../src/modules/animation/Animation.cpp#L809)。
- `getLocalScaleZ(boneIndex: int)` → `float`；[绑定实现 L810](../../../../src/modules/animation/Animation.cpp#L810)。
- `setLocalRotation(boneIndex: int, x: float, y: float, z: float, w: float)` → `void`；[绑定实现 L799](../../../../src/modules/animation/Animation.cpp#L799)。
- `setLocalScale(boneIndex: int, x: float, y: float, z: float)` → `void`；[绑定实现 L800](../../../../src/modules/animation/Animation.cpp#L800)。

## AnimSkin

- `getInfluenceCount()` → `int`；[绑定实现 L861](../../../../src/modules/animation/Animation.cpp#L861)。
- `getSkinnedPositionY(vertexIndex: int)` → `float`；[绑定实现 L878](../../../../src/modules/animation/Animation.cpp#L878)。
- `getSkinnedPositionZ(vertexIndex: int)` → `float`；[绑定实现 L879](../../../../src/modules/animation/Animation.cpp#L879)。

## AnimStateMachine

- `getBool(name: string)` → `bool`；[绑定实现 L1034](../../../../src/modules/animation/Animation.cpp#L1034)。
- `getCurrentState()` → `string`；[绑定实现 L1023](../../../../src/modules/animation/Animation.cpp#L1023)。
- `getFloat(name: string)` → `float`；[绑定实现 L1032](../../../../src/modules/animation/Animation.cpp#L1032)。
- `getStateCount()` → `int`；[绑定实现 L1024](../../../../src/modules/animation/Animation.cpp#L1024)。
- `getStateTime()` → `float`；[绑定实现 L1038](../../../../src/modules/animation/Animation.cpp#L1038)。
- `hasState(name: string)` → `bool`；[绑定实现 L1019](../../../../src/modules/animation/Animation.cpp#L1019)。
- `isBlending()` → `bool`；[绑定实现 L1039](../../../../src/modules/animation/Animation.cpp#L1039)。
- `resetTrigger(name: string)` → `void`；[绑定实现 L1036](../../../../src/modules/animation/Animation.cpp#L1036)。
- `setHasExitTime(transitionId: int, enabled: bool)` → `void`；[绑定实现 L1030](../../../../src/modules/animation/Animation.cpp#L1030)。

## AnimTrail

- `getColorA()` → `float`；[绑定实现 L1170](../../../../src/modules/animation/Animation.cpp#L1170)。
- `getColorB()` → `float`；[绑定实现 L1169](../../../../src/modules/animation/Animation.cpp#L1169)。
- `getColorG()` → `float`；[绑定实现 L1168](../../../../src/modules/animation/Animation.cpp#L1168)。
- `getColorR()` → `float`；[绑定实现 L1167](../../../../src/modules/animation/Animation.cpp#L1167)。
- `getDrawOffsetX()` → `float`；[绑定实现 L1179](../../../../src/modules/animation/Animation.cpp#L1179)。
- `getDrawOffsetY()` → `float`；[绑定实现 L1180](../../../../src/modules/animation/Animation.cpp#L1180)。
- `getDrawScaleX()` → `float`；[绑定实现 L1176](../../../../src/modules/animation/Animation.cpp#L1176)。
- `getDrawScaleY()` → `float`；[绑定实现 L1177](../../../../src/modules/animation/Animation.cpp#L1177)。
- `getPointX(index: int)` → `float`；[绑定实现 L1188](../../../../src/modules/animation/Animation.cpp#L1188)。
- `getPointY(index: int)` → `float`；[绑定实现 L1189](../../../../src/modules/animation/Animation.cpp#L1189)。
- `getPointZ(index: int)` → `float`；[绑定实现 L1190](../../../../src/modules/animation/Animation.cpp#L1190)。

## DynamicBoneSolver

- `setColliderCenter(index: int, x: float, y: float, z: float)` → `void`；[绑定实现 L1129](../../../../src/modules/animation/Animation.cpp#L1129)。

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

- `getAtlas()` → `SpineAtlas`；[绑定实现 L1357](../../../../src/modules/animation/Animation.cpp#L1357)。
- `getDrawSlotHeight(index: int)` → `float`；[绑定实现 L1395](../../../../src/modules/animation/Animation.cpp#L1395)。
- `getDrawSlotRegion(index: int)` → `string`；[绑定实现 L1397](../../../../src/modules/animation/Animation.cpp#L1397)。
- `getDrawSlotRotation(index: int)` → `float`；[绑定实现 L1396](../../../../src/modules/animation/Animation.cpp#L1396)。
- `getDrawSlotWidth(index: int)` → `float`；[绑定实现 L1394](../../../../src/modules/animation/Animation.cpp#L1394)。
- `getDrawSlotY(index: int)` → `float`；[绑定实现 L1393](../../../../src/modules/animation/Animation.cpp#L1393)。
- `getFlipY()` → `bool`；[绑定实现 L1372](../../../../src/modules/animation/Animation.cpp#L1372)。
- `getPageTexture(pageIndex: int)` → `Texture`；[绑定实现 L1360](../../../../src/modules/animation/Animation.cpp#L1360)。
- `getScaleX()` → `float`；[绑定实现 L1377](../../../../src/modules/animation/Animation.cpp#L1377)。
- `getScaleY()` → `float`；[绑定实现 L1378](../../../../src/modules/animation/Animation.cpp#L1378)。
- `getTime()` → `float`；[绑定实现 L1368](../../../../src/modules/animation/Animation.cpp#L1368)。
- `isPlaying()` → `bool`；[绑定实现 L1382](../../../../src/modules/animation/Animation.cpp#L1382)。

## SpineAtlas

- `getPageCount()` → `int`；[绑定实现 L1293](../../../../src/modules/animation/Animation.cpp#L1293)。
- `getPageHeight(pageIndex: int)` → `int`；[绑定实现 L1296](../../../../src/modules/animation/Animation.cpp#L1296)。
- `getPageName(pageIndex: int)` → `string`；[绑定实现 L1294](../../../../src/modules/animation/Animation.cpp#L1294)。
- `getPageWidth(pageIndex: int)` → `int`；[绑定实现 L1295](../../../../src/modules/animation/Animation.cpp#L1295)。
- `getRegionCount()` → `int`；[绑定实现 L1297](../../../../src/modules/animation/Animation.cpp#L1297)。
- `getRegionHeight(index: int)` → `int`；[绑定实现 L1304](../../../../src/modules/animation/Animation.cpp#L1304)。
- `getRegionName(index: int)` → `string`；[绑定实现 L1299](../../../../src/modules/animation/Animation.cpp#L1299)。
- `getRegionPage(index: int)` → `int`；[绑定实现 L1300](../../../../src/modules/animation/Animation.cpp#L1300)。
- `getRegionRotate(index: int)` → `bool`；[绑定实现 L1305](../../../../src/modules/animation/Animation.cpp#L1305)。
- `getRegionWidth(index: int)` → `int`；[绑定实现 L1303](../../../../src/modules/animation/Animation.cpp#L1303)。
- `getRegionX(index: int)` → `int`；[绑定实现 L1301](../../../../src/modules/animation/Animation.cpp#L1301)。
- `getRegionY(index: int)` → `int`；[绑定实现 L1302](../../../../src/modules/animation/Animation.cpp#L1302)。

## SpineSkeleton

- `getBoneWorldRotation(index: int)` → `float`；[绑定实现 L1348](../../../../src/modules/animation/Animation.cpp#L1348)。
- `getBoneWorldX(index: int)` → `float`；[绑定实现 L1346](../../../../src/modules/animation/Animation.cpp#L1346)。
- `getBoneWorldY(index: int)` → `float`；[绑定实现 L1347](../../../../src/modules/animation/Animation.cpp#L1347)。
- `getData()` → `SpineSkeletonData`；[绑定实现 L1340](../../../../src/modules/animation/Animation.cpp#L1340)。
- `setSlotAttachmentName(slotIndex: int, name: string)` → `void`；[绑定实现 L1351](../../../../src/modules/animation/Animation.cpp#L1351)。

## SpineSkeletonData

- `findSkin(name: string)` → `int`；[绑定实现 L1330](../../../../src/modules/animation/Animation.cpp#L1330)。
- `getAnimationCount()` → `int`；[绑定实现 L1332](../../../../src/modules/animation/Animation.cpp#L1332)。
- `getAnimationName(index: int)` → `string`；[绑定实现 L1334](../../../../src/modules/animation/Animation.cpp#L1334)。
- `getBoneParent(index: int)` → `int`；[绑定实现 L1324](../../../../src/modules/animation/Animation.cpp#L1324)。
- `getSkinCount()` → `int`；[绑定实现 L1329](../../../../src/modules/animation/Animation.cpp#L1329)。
- `getSkinName(index: int)` → `string`；[绑定实现 L1331](../../../../src/modules/animation/Animation.cpp#L1331)。
- `getSlotBone(index: int)` → `int`；[绑定实现 L1328](../../../../src/modules/animation/Animation.cpp#L1328)。
- `getSlotName(index: int)` → `string`；[绑定实现 L1327](../../../../src/modules/animation/Animation.cpp#L1327)。
- `getSpineVersion()` → `string`；[绑定实现 L1320](../../../../src/modules/animation/Animation.cpp#L1320)。

## SpriteAnim

- `getBoundQuad()` → `Quad`；[绑定实现 L1276](../../../../src/modules/animation/Animation.cpp#L1276)。
- `getClipFrame()` → `int`；[绑定实现 L1272](../../../../src/modules/animation/Animation.cpp#L1272)。
- `getTime()` → `float`；[绑定实现 L1262](../../../../src/modules/animation/Animation.cpp#L1262)。
- `isPlaying()` → `bool`；[绑定实现 L1265](../../../../src/modules/animation/Animation.cpp#L1265)。
- `unbindQuad()` → `void`；[绑定实现 L1275](../../../../src/modules/animation/Animation.cpp#L1275)。

## SpriteClip

- `getFrameDuration(index: int)` → `float`；[绑定实现 L1233](../../../../src/modules/animation/Animation.cpp#L1233)。

## 接收者见绑定源码

- `newLatticeFromModel(model: ModelData, meshIndex: int, divX: int, divY: int, divZ: int)` → `AnimLattice`；[绑定实现 L36](../../../../src/modules/animation/AnimationModelImport.cpp#L36)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
