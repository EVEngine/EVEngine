# animation：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## AnimClip

- `getSampleRate()` → `float`；[绑定实现 L140](../../../../src/modules/animation/AnimationClipBindings.cpp#L140)。

## AnimLattice

- `bindModel(model: ModelData, meshIndex: int)` → `void`；[绑定实现 L925](../../../../src/modules/animation/Animation.cpp#L925)。
- `bindPositionsFromArray(arr: Array<dynamic>)` → `void`；[绑定实现 L927](../../../../src/modules/animation/Animation.cpp#L927)。
- `clearBind()` → `void`；[绑定实现 L929](../../../../src/modules/animation/Animation.cpp#L929)。
- `getDeformedNormals()` → `Array<dynamic>`；[绑定实现 L950](../../../../src/modules/animation/Animation.cpp#L950)。
- `getDeformedPositionX(vertexIndex: int)` → `float`；[绑定实现 L946](../../../../src/modules/animation/Animation.cpp#L946)。
- `getDeformedPositionY(vertexIndex: int)` → `float`；[绑定实现 L947](../../../../src/modules/animation/Animation.cpp#L947)。
- `getDeformedPositionZ(vertexIndex: int)` → `float`；[绑定实现 L948](../../../../src/modules/animation/Animation.cpp#L948)。
- `getDeformedPositions()` → `Array<dynamic>`；[绑定实现 L949](../../../../src/modules/animation/Animation.cpp#L949)。
- `getPointOffsetX(ix: int, iy: int, iz: int)` → `float`；[绑定实现 L921](../../../../src/modules/animation/Animation.cpp#L921)。
- `getPointOffsetY(ix: int, iy: int, iz: int)` → `float`；[绑定实现 L922](../../../../src/modules/animation/Animation.cpp#L922)。
- `getPointOffsetZ(ix: int, iy: int, iz: int)` → `float`；[绑定实现 L923](../../../../src/modules/animation/Animation.cpp#L923)。
- `getPointScaleX(ix: int, iy: int, iz: int)` → `float`；[绑定实现 L918](../../../../src/modules/animation/Animation.cpp#L918)。
- `getPointScaleY(ix: int, iy: int, iz: int)` → `float`；[绑定实现 L919](../../../../src/modules/animation/Animation.cpp#L919)。
- `getPointScaleZ(ix: int, iy: int, iz: int)` → `float`；[绑定实现 L920](../../../../src/modules/animation/Animation.cpp#L920)。
- `hasDeformedNormals()` → `bool`；[绑定实现 L945](../../../../src/modules/animation/Animation.cpp#L945)。
- `hasDeformedPositions()` → `bool`；[绑定实现 L944](../../../../src/modules/animation/Animation.cpp#L944)。
- `updateDeformedNormalsFromArray(posArr: Array<dynamic>, nrmArr: Array<dynamic>)` → `bool`；[绑定实现 L940](../../../../src/modules/animation/Animation.cpp#L940)。
- `updateDeformedPositions(inPosXYZ: Array<dynamic>)` → `bool`；[绑定实现 L934](../../../../src/modules/animation/Animation.cpp#L934)。
- `updateDeformedPositionsFromArray(arr: Array<dynamic>)` → `bool`；[绑定实现 L937](../../../../src/modules/animation/Animation.cpp#L937)。

## AnimPlayer

- `getTime()` → `float`；[绑定实现 L64](../../../../src/modules/animation/AnimationPlayerBindings.cpp#L64)。
- `isPlaying()` → `bool`；[绑定实现 L67](../../../../src/modules/animation/AnimationPlayerBindings.cpp#L67)。

## AnimPose

- `getLocalPositionX(boneIndex: int)` → `float`；[绑定实现 L808](../../../../src/modules/animation/Animation.cpp#L808)。
- `getLocalPositionY(boneIndex: int)` → `float`；[绑定实现 L809](../../../../src/modules/animation/Animation.cpp#L809)。
- `getLocalPositionZ(boneIndex: int)` → `float`；[绑定实现 L810](../../../../src/modules/animation/Animation.cpp#L810)。
- `getLocalRotationW(boneIndex: int)` → `float`；[绑定实现 L814](../../../../src/modules/animation/Animation.cpp#L814)。
- `getLocalRotationX(boneIndex: int)` → `float`；[绑定实现 L811](../../../../src/modules/animation/Animation.cpp#L811)。
- `getLocalRotationY(boneIndex: int)` → `float`；[绑定实现 L812](../../../../src/modules/animation/Animation.cpp#L812)。
- `getLocalRotationZ(boneIndex: int)` → `float`；[绑定实现 L813](../../../../src/modules/animation/Animation.cpp#L813)。
- `getLocalScaleX(boneIndex: int)` → `float`；[绑定实现 L815](../../../../src/modules/animation/Animation.cpp#L815)。
- `getLocalScaleY(boneIndex: int)` → `float`；[绑定实现 L816](../../../../src/modules/animation/Animation.cpp#L816)。
- `getLocalScaleZ(boneIndex: int)` → `float`；[绑定实现 L817](../../../../src/modules/animation/Animation.cpp#L817)。
- `setLocalRotation(boneIndex: int, x: float, y: float, z: float, w: float)` → `void`；[绑定实现 L806](../../../../src/modules/animation/Animation.cpp#L806)。
- `setLocalScale(boneIndex: int, x: float, y: float, z: float)` → `void`；[绑定实现 L807](../../../../src/modules/animation/Animation.cpp#L807)。

## AnimSkin

- `getInfluenceCount()` → `int`；[绑定实现 L868](../../../../src/modules/animation/Animation.cpp#L868)。
- `getSkinnedPositionY(vertexIndex: int)` → `float`；[绑定实现 L885](../../../../src/modules/animation/Animation.cpp#L885)。
- `getSkinnedPositionZ(vertexIndex: int)` → `float`；[绑定实现 L886](../../../../src/modules/animation/Animation.cpp#L886)。

## AnimStateMachine

- `getBool(name: string)` → `bool`；[绑定实现 L1041](../../../../src/modules/animation/Animation.cpp#L1041)。
- `getCurrentState()` → `string`；[绑定实现 L1030](../../../../src/modules/animation/Animation.cpp#L1030)。
- `getFloat(name: string)` → `float`；[绑定实现 L1039](../../../../src/modules/animation/Animation.cpp#L1039)。
- `getStateCount()` → `int`；[绑定实现 L1031](../../../../src/modules/animation/Animation.cpp#L1031)。
- `getStateTime()` → `float`；[绑定实现 L1045](../../../../src/modules/animation/Animation.cpp#L1045)。
- `hasState(name: string)` → `bool`；[绑定实现 L1026](../../../../src/modules/animation/Animation.cpp#L1026)。
- `isBlending()` → `bool`；[绑定实现 L1046](../../../../src/modules/animation/Animation.cpp#L1046)。
- `resetTrigger(name: string)` → `void`；[绑定实现 L1043](../../../../src/modules/animation/Animation.cpp#L1043)。
- `setHasExitTime(transitionId: int, enabled: bool)` → `void`；[绑定实现 L1037](../../../../src/modules/animation/Animation.cpp#L1037)。

## AnimTrail

- `getColorA()` → `float`；[绑定实现 L1177](../../../../src/modules/animation/Animation.cpp#L1177)。
- `getColorB()` → `float`；[绑定实现 L1176](../../../../src/modules/animation/Animation.cpp#L1176)。
- `getColorG()` → `float`；[绑定实现 L1175](../../../../src/modules/animation/Animation.cpp#L1175)。
- `getColorR()` → `float`；[绑定实现 L1174](../../../../src/modules/animation/Animation.cpp#L1174)。
- `getDrawOffsetX()` → `float`；[绑定实现 L1186](../../../../src/modules/animation/Animation.cpp#L1186)。
- `getDrawOffsetY()` → `float`；[绑定实现 L1187](../../../../src/modules/animation/Animation.cpp#L1187)。
- `getDrawScaleX()` → `float`；[绑定实现 L1183](../../../../src/modules/animation/Animation.cpp#L1183)。
- `getDrawScaleY()` → `float`；[绑定实现 L1184](../../../../src/modules/animation/Animation.cpp#L1184)。
- `getPointX(index: int)` → `float`；[绑定实现 L1195](../../../../src/modules/animation/Animation.cpp#L1195)。
- `getPointY(index: int)` → `float`；[绑定实现 L1196](../../../../src/modules/animation/Animation.cpp#L1196)。
- `getPointZ(index: int)` → `float`；[绑定实现 L1197](../../../../src/modules/animation/Animation.cpp#L1197)。

## DynamicBoneSolver

- `setColliderCenter(index: int, x: float, y: float, z: float)` → `void`；[绑定实现 L1136](../../../../src/modules/animation/Animation.cpp#L1136)。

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

- `getAtlas()` → `SpineAtlas`；[绑定实现 L1364](../../../../src/modules/animation/Animation.cpp#L1364)。
- `getDrawSlotHeight(index: int)` → `float`；[绑定实现 L1402](../../../../src/modules/animation/Animation.cpp#L1402)。
- `getDrawSlotRegion(index: int)` → `string`；[绑定实现 L1404](../../../../src/modules/animation/Animation.cpp#L1404)。
- `getDrawSlotRotation(index: int)` → `float`；[绑定实现 L1403](../../../../src/modules/animation/Animation.cpp#L1403)。
- `getDrawSlotWidth(index: int)` → `float`；[绑定实现 L1401](../../../../src/modules/animation/Animation.cpp#L1401)。
- `getDrawSlotY(index: int)` → `float`；[绑定实现 L1400](../../../../src/modules/animation/Animation.cpp#L1400)。
- `getFlipY()` → `bool`；[绑定实现 L1379](../../../../src/modules/animation/Animation.cpp#L1379)。
- `getPageTexture(pageIndex: int)` → `Texture`；[绑定实现 L1367](../../../../src/modules/animation/Animation.cpp#L1367)。
- `getScaleX()` → `float`；[绑定实现 L1384](../../../../src/modules/animation/Animation.cpp#L1384)。
- `getScaleY()` → `float`；[绑定实现 L1385](../../../../src/modules/animation/Animation.cpp#L1385)。
- `getTime()` → `float`；[绑定实现 L1375](../../../../src/modules/animation/Animation.cpp#L1375)。
- `isPlaying()` → `bool`；[绑定实现 L1389](../../../../src/modules/animation/Animation.cpp#L1389)。

## SpineAtlas

- `getPageCount()` → `int`；[绑定实现 L1300](../../../../src/modules/animation/Animation.cpp#L1300)。
- `getPageHeight(pageIndex: int)` → `int`；[绑定实现 L1303](../../../../src/modules/animation/Animation.cpp#L1303)。
- `getPageName(pageIndex: int)` → `string`；[绑定实现 L1301](../../../../src/modules/animation/Animation.cpp#L1301)。
- `getPageWidth(pageIndex: int)` → `int`；[绑定实现 L1302](../../../../src/modules/animation/Animation.cpp#L1302)。
- `getRegionCount()` → `int`；[绑定实现 L1304](../../../../src/modules/animation/Animation.cpp#L1304)。
- `getRegionHeight(index: int)` → `int`；[绑定实现 L1311](../../../../src/modules/animation/Animation.cpp#L1311)。
- `getRegionName(index: int)` → `string`；[绑定实现 L1306](../../../../src/modules/animation/Animation.cpp#L1306)。
- `getRegionPage(index: int)` → `int`；[绑定实现 L1307](../../../../src/modules/animation/Animation.cpp#L1307)。
- `getRegionRotate(index: int)` → `bool`；[绑定实现 L1312](../../../../src/modules/animation/Animation.cpp#L1312)。
- `getRegionWidth(index: int)` → `int`；[绑定实现 L1310](../../../../src/modules/animation/Animation.cpp#L1310)。
- `getRegionX(index: int)` → `int`；[绑定实现 L1308](../../../../src/modules/animation/Animation.cpp#L1308)。
- `getRegionY(index: int)` → `int`；[绑定实现 L1309](../../../../src/modules/animation/Animation.cpp#L1309)。

## SpineSkeleton

- `getBoneWorldRotation(index: int)` → `float`；[绑定实现 L1355](../../../../src/modules/animation/Animation.cpp#L1355)。
- `getBoneWorldX(index: int)` → `float`；[绑定实现 L1353](../../../../src/modules/animation/Animation.cpp#L1353)。
- `getBoneWorldY(index: int)` → `float`；[绑定实现 L1354](../../../../src/modules/animation/Animation.cpp#L1354)。
- `getData()` → `SpineSkeletonData`；[绑定实现 L1347](../../../../src/modules/animation/Animation.cpp#L1347)。
- `setSlotAttachmentName(slotIndex: int, name: string)` → `void`；[绑定实现 L1358](../../../../src/modules/animation/Animation.cpp#L1358)。

## SpineSkeletonData

- `findSkin(name: string)` → `int`；[绑定实现 L1337](../../../../src/modules/animation/Animation.cpp#L1337)。
- `getAnimationCount()` → `int`；[绑定实现 L1339](../../../../src/modules/animation/Animation.cpp#L1339)。
- `getAnimationName(index: int)` → `string`；[绑定实现 L1341](../../../../src/modules/animation/Animation.cpp#L1341)。
- `getBoneParent(index: int)` → `int`；[绑定实现 L1331](../../../../src/modules/animation/Animation.cpp#L1331)。
- `getSkinCount()` → `int`；[绑定实现 L1336](../../../../src/modules/animation/Animation.cpp#L1336)。
- `getSkinName(index: int)` → `string`；[绑定实现 L1338](../../../../src/modules/animation/Animation.cpp#L1338)。
- `getSlotBone(index: int)` → `int`；[绑定实现 L1335](../../../../src/modules/animation/Animation.cpp#L1335)。
- `getSlotName(index: int)` → `string`；[绑定实现 L1334](../../../../src/modules/animation/Animation.cpp#L1334)。
- `getSpineVersion()` → `string`；[绑定实现 L1327](../../../../src/modules/animation/Animation.cpp#L1327)。

## SpriteAnim

- `getBoundQuad()` → `Quad`；[绑定实现 L1283](../../../../src/modules/animation/Animation.cpp#L1283)。
- `getClipFrame()` → `int`；[绑定实现 L1279](../../../../src/modules/animation/Animation.cpp#L1279)。
- `getTime()` → `float`；[绑定实现 L1269](../../../../src/modules/animation/Animation.cpp#L1269)。
- `isPlaying()` → `bool`；[绑定实现 L1272](../../../../src/modules/animation/Animation.cpp#L1272)。
- `unbindQuad()` → `void`；[绑定实现 L1282](../../../../src/modules/animation/Animation.cpp#L1282)。

## SpriteClip

- `getFrameDuration(index: int)` → `float`；[绑定实现 L1240](../../../../src/modules/animation/Animation.cpp#L1240)。

## 接收者见绑定源码

- `newLatticeFromModel(model: ModelData, meshIndex: int, divX: int, divY: int, divZ: int)` → `AnimLattice`；[绑定实现 L36](../../../../src/modules/animation/AnimationModelImport.cpp#L36)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
