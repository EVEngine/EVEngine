# animation：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## AnimClip

- `getSampleRate()` → `float`；[绑定实现 L117](../../../../src/modules/animation/AnimationClipBindings.cpp#L117)。

## AnimLattice

- `bindModel(model: ModelData, meshIndex: int)` → `void`；[绑定实现 L887](../../../../src/modules/animation/Animation.cpp#L887)。
- `bindPositionsFromArray(arr: Array<dynamic>)` → `void`；[绑定实现 L888](../../../../src/modules/animation/Animation.cpp#L888)。
- `clearBind()` → `void`；[绑定实现 L890](../../../../src/modules/animation/Animation.cpp#L890)。
- `getDeformedNormals()` → `Array<dynamic>`；[绑定实现 L911](../../../../src/modules/animation/Animation.cpp#L911)。
- `getDeformedPositionX(vertexIndex: int)` → `float`；[绑定实现 L907](../../../../src/modules/animation/Animation.cpp#L907)。
- `getDeformedPositionY(vertexIndex: int)` → `float`；[绑定实现 L908](../../../../src/modules/animation/Animation.cpp#L908)。
- `getDeformedPositionZ(vertexIndex: int)` → `float`；[绑定实现 L909](../../../../src/modules/animation/Animation.cpp#L909)。
- `getDeformedPositions()` → `Array<dynamic>`；[绑定实现 L910](../../../../src/modules/animation/Animation.cpp#L910)。
- `getPointOffsetX(ix: int, iy: int, iz: int)` → `float`；[绑定实现 L884](../../../../src/modules/animation/Animation.cpp#L884)。
- `getPointOffsetY(ix: int, iy: int, iz: int)` → `float`；[绑定实现 L885](../../../../src/modules/animation/Animation.cpp#L885)。
- `getPointOffsetZ(ix: int, iy: int, iz: int)` → `float`；[绑定实现 L886](../../../../src/modules/animation/Animation.cpp#L886)。
- `getPointScaleX(ix: int, iy: int, iz: int)` → `float`；[绑定实现 L881](../../../../src/modules/animation/Animation.cpp#L881)。
- `getPointScaleY(ix: int, iy: int, iz: int)` → `float`；[绑定实现 L882](../../../../src/modules/animation/Animation.cpp#L882)。
- `getPointScaleZ(ix: int, iy: int, iz: int)` → `float`；[绑定实现 L883](../../../../src/modules/animation/Animation.cpp#L883)。
- `hasDeformedNormals()` → `bool`；[绑定实现 L906](../../../../src/modules/animation/Animation.cpp#L906)。
- `hasDeformedPositions()` → `bool`；[绑定实现 L905](../../../../src/modules/animation/Animation.cpp#L905)。
- `updateDeformedNormalsFromArray(posArr: Array<dynamic>, nrmArr: Array<dynamic>)` → `bool`；[绑定实现 L901](../../../../src/modules/animation/Animation.cpp#L901)。
- `updateDeformedPositions(inPosXYZ: Array<dynamic>)` → `bool`；[绑定实现 L895](../../../../src/modules/animation/Animation.cpp#L895)。
- `updateDeformedPositionsFromArray(arr: Array<dynamic>)` → `bool`；[绑定实现 L898](../../../../src/modules/animation/Animation.cpp#L898)。

## AnimPlayer

- `getTime()` → `float`；[绑定实现 L51](../../../../src/modules/animation/AnimationPlayerBindings.cpp#L51)。
- `isPlaying()` → `bool`；[绑定实现 L54](../../../../src/modules/animation/AnimationPlayerBindings.cpp#L54)。

## AnimPose

- `getLocalPositionX(boneIndex: int)` → `float`；[绑定实现 L774](../../../../src/modules/animation/Animation.cpp#L774)。
- `getLocalPositionY(boneIndex: int)` → `float`；[绑定实现 L775](../../../../src/modules/animation/Animation.cpp#L775)。
- `getLocalPositionZ(boneIndex: int)` → `float`；[绑定实现 L776](../../../../src/modules/animation/Animation.cpp#L776)。
- `getLocalRotationW(boneIndex: int)` → `float`；[绑定实现 L780](../../../../src/modules/animation/Animation.cpp#L780)。
- `getLocalRotationX(boneIndex: int)` → `float`；[绑定实现 L777](../../../../src/modules/animation/Animation.cpp#L777)。
- `getLocalRotationY(boneIndex: int)` → `float`；[绑定实现 L778](../../../../src/modules/animation/Animation.cpp#L778)。
- `getLocalRotationZ(boneIndex: int)` → `float`；[绑定实现 L779](../../../../src/modules/animation/Animation.cpp#L779)。
- `getLocalScaleX(boneIndex: int)` → `float`；[绑定实现 L781](../../../../src/modules/animation/Animation.cpp#L781)。
- `getLocalScaleY(boneIndex: int)` → `float`；[绑定实现 L782](../../../../src/modules/animation/Animation.cpp#L782)。
- `getLocalScaleZ(boneIndex: int)` → `float`；[绑定实现 L783](../../../../src/modules/animation/Animation.cpp#L783)。
- `setLocalRotation(boneIndex: int, x: float, y: float, z: float, w: float)` → `void`；[绑定实现 L772](../../../../src/modules/animation/Animation.cpp#L772)。
- `setLocalScale(boneIndex: int, x: float, y: float, z: float)` → `void`；[绑定实现 L773](../../../../src/modules/animation/Animation.cpp#L773)。

## AnimSkin

- `getInfluenceCount()` → `int`；[绑定实现 L831](../../../../src/modules/animation/Animation.cpp#L831)。
- `getSkinnedPositionY(vertexIndex: int)` → `float`；[绑定实现 L848](../../../../src/modules/animation/Animation.cpp#L848)。
- `getSkinnedPositionZ(vertexIndex: int)` → `float`；[绑定实现 L849](../../../../src/modules/animation/Animation.cpp#L849)。

## AnimStateMachine

- `getBool(name: string)` → `bool`；[绑定实现 L996](../../../../src/modules/animation/Animation.cpp#L996)。
- `getCurrentState()` → `string`；[绑定实现 L985](../../../../src/modules/animation/Animation.cpp#L985)。
- `getFloat(name: string)` → `float`；[绑定实现 L994](../../../../src/modules/animation/Animation.cpp#L994)。
- `getStateCount()` → `int`；[绑定实现 L986](../../../../src/modules/animation/Animation.cpp#L986)。
- `getStateTime()` → `float`；[绑定实现 L1000](../../../../src/modules/animation/Animation.cpp#L1000)。
- `hasState(name: string)` → `bool`；[绑定实现 L984](../../../../src/modules/animation/Animation.cpp#L984)。
- `isBlending()` → `bool`；[绑定实现 L1001](../../../../src/modules/animation/Animation.cpp#L1001)。
- `resetTrigger(name: string)` → `void`；[绑定实现 L998](../../../../src/modules/animation/Animation.cpp#L998)。
- `setHasExitTime(transitionId: int, enabled: bool)` → `void`；[绑定实现 L992](../../../../src/modules/animation/Animation.cpp#L992)。

## AnimTrail

- `getColorA()` → `float`；[绑定实现 L1132](../../../../src/modules/animation/Animation.cpp#L1132)。
- `getColorB()` → `float`；[绑定实现 L1131](../../../../src/modules/animation/Animation.cpp#L1131)。
- `getColorG()` → `float`；[绑定实现 L1130](../../../../src/modules/animation/Animation.cpp#L1130)。
- `getColorR()` → `float`；[绑定实现 L1129](../../../../src/modules/animation/Animation.cpp#L1129)。
- `getDrawOffsetX()` → `float`；[绑定实现 L1141](../../../../src/modules/animation/Animation.cpp#L1141)。
- `getDrawOffsetY()` → `float`；[绑定实现 L1142](../../../../src/modules/animation/Animation.cpp#L1142)。
- `getDrawScaleX()` → `float`；[绑定实现 L1138](../../../../src/modules/animation/Animation.cpp#L1138)。
- `getDrawScaleY()` → `float`；[绑定实现 L1139](../../../../src/modules/animation/Animation.cpp#L1139)。
- `getPointX(index: int)` → `float`；[绑定实现 L1150](../../../../src/modules/animation/Animation.cpp#L1150)。
- `getPointY(index: int)` → `float`；[绑定实现 L1151](../../../../src/modules/animation/Animation.cpp#L1151)。
- `getPointZ(index: int)` → `float`；[绑定实现 L1152](../../../../src/modules/animation/Animation.cpp#L1152)。

## DynamicBoneSolver

- `setColliderCenter(index: int, x: float, y: float, z: float)` → `void`；[绑定实现 L1091](../../../../src/modules/animation/Animation.cpp#L1091)。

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

- `getAtlas()` → `SpineAtlas`；[绑定实现 L1319](../../../../src/modules/animation/Animation.cpp#L1319)。
- `getDrawSlotHeight(index: int)` → `float`；[绑定实现 L1357](../../../../src/modules/animation/Animation.cpp#L1357)。
- `getDrawSlotRegion(index: int)` → `string`；[绑定实现 L1359](../../../../src/modules/animation/Animation.cpp#L1359)。
- `getDrawSlotRotation(index: int)` → `float`；[绑定实现 L1358](../../../../src/modules/animation/Animation.cpp#L1358)。
- `getDrawSlotWidth(index: int)` → `float`；[绑定实现 L1356](../../../../src/modules/animation/Animation.cpp#L1356)。
- `getDrawSlotY(index: int)` → `float`；[绑定实现 L1355](../../../../src/modules/animation/Animation.cpp#L1355)。
- `getFlipY()` → `bool`；[绑定实现 L1334](../../../../src/modules/animation/Animation.cpp#L1334)。
- `getPageTexture(pageIndex: int)` → `Texture`；[绑定实现 L1322](../../../../src/modules/animation/Animation.cpp#L1322)。
- `getScaleX()` → `float`；[绑定实现 L1339](../../../../src/modules/animation/Animation.cpp#L1339)。
- `getScaleY()` → `float`；[绑定实现 L1340](../../../../src/modules/animation/Animation.cpp#L1340)。
- `getTime()` → `float`；[绑定实现 L1330](../../../../src/modules/animation/Animation.cpp#L1330)。
- `isPlaying()` → `bool`；[绑定实现 L1344](../../../../src/modules/animation/Animation.cpp#L1344)。

## SpineAtlas

- `getPageCount()` → `int`；[绑定实现 L1255](../../../../src/modules/animation/Animation.cpp#L1255)。
- `getPageHeight(pageIndex: int)` → `int`；[绑定实现 L1258](../../../../src/modules/animation/Animation.cpp#L1258)。
- `getPageName(pageIndex: int)` → `string`；[绑定实现 L1256](../../../../src/modules/animation/Animation.cpp#L1256)。
- `getPageWidth(pageIndex: int)` → `int`；[绑定实现 L1257](../../../../src/modules/animation/Animation.cpp#L1257)。
- `getRegionCount()` → `int`；[绑定实现 L1259](../../../../src/modules/animation/Animation.cpp#L1259)。
- `getRegionHeight(index: int)` → `int`；[绑定实现 L1266](../../../../src/modules/animation/Animation.cpp#L1266)。
- `getRegionName(index: int)` → `string`；[绑定实现 L1261](../../../../src/modules/animation/Animation.cpp#L1261)。
- `getRegionPage(index: int)` → `int`；[绑定实现 L1262](../../../../src/modules/animation/Animation.cpp#L1262)。
- `getRegionRotate(index: int)` → `bool`；[绑定实现 L1267](../../../../src/modules/animation/Animation.cpp#L1267)。
- `getRegionWidth(index: int)` → `int`；[绑定实现 L1265](../../../../src/modules/animation/Animation.cpp#L1265)。
- `getRegionX(index: int)` → `int`；[绑定实现 L1263](../../../../src/modules/animation/Animation.cpp#L1263)。
- `getRegionY(index: int)` → `int`；[绑定实现 L1264](../../../../src/modules/animation/Animation.cpp#L1264)。

## SpineSkeleton

- `getBoneWorldRotation(index: int)` → `float`；[绑定实现 L1310](../../../../src/modules/animation/Animation.cpp#L1310)。
- `getBoneWorldX(index: int)` → `float`；[绑定实现 L1308](../../../../src/modules/animation/Animation.cpp#L1308)。
- `getBoneWorldY(index: int)` → `float`；[绑定实现 L1309](../../../../src/modules/animation/Animation.cpp#L1309)。
- `getData()` → `SpineSkeletonData`；[绑定实现 L1302](../../../../src/modules/animation/Animation.cpp#L1302)。
- `setSlotAttachmentName(slotIndex: int, name: string)` → `void`；[绑定实现 L1313](../../../../src/modules/animation/Animation.cpp#L1313)。

## SpineSkeletonData

- `findSkin(name: string)` → `int`；[绑定实现 L1292](../../../../src/modules/animation/Animation.cpp#L1292)。
- `getAnimationCount()` → `int`；[绑定实现 L1294](../../../../src/modules/animation/Animation.cpp#L1294)。
- `getAnimationName(index: int)` → `string`；[绑定实现 L1296](../../../../src/modules/animation/Animation.cpp#L1296)。
- `getBoneParent(index: int)` → `int`；[绑定实现 L1286](../../../../src/modules/animation/Animation.cpp#L1286)。
- `getSkinCount()` → `int`；[绑定实现 L1291](../../../../src/modules/animation/Animation.cpp#L1291)。
- `getSkinName(index: int)` → `string`；[绑定实现 L1293](../../../../src/modules/animation/Animation.cpp#L1293)。
- `getSlotBone(index: int)` → `int`；[绑定实现 L1290](../../../../src/modules/animation/Animation.cpp#L1290)。
- `getSlotName(index: int)` → `string`；[绑定实现 L1289](../../../../src/modules/animation/Animation.cpp#L1289)。
- `getSpineVersion()` → `string`；[绑定实现 L1282](../../../../src/modules/animation/Animation.cpp#L1282)。

## SpriteAnim

- `getBoundQuad()` → `Quad`；[绑定实现 L1238](../../../../src/modules/animation/Animation.cpp#L1238)。
- `getClipFrame()` → `int`；[绑定实现 L1234](../../../../src/modules/animation/Animation.cpp#L1234)。
- `getTime()` → `float`；[绑定实现 L1224](../../../../src/modules/animation/Animation.cpp#L1224)。
- `isPlaying()` → `bool`；[绑定实现 L1227](../../../../src/modules/animation/Animation.cpp#L1227)。
- `unbindQuad()` → `void`；[绑定实现 L1237](../../../../src/modules/animation/Animation.cpp#L1237)。

## SpriteClip

- `getFrameDuration(index: int)` → `float`；[绑定实现 L1195](../../../../src/modules/animation/Animation.cpp#L1195)。

## 接收者见绑定源码

- `newLatticeFromModel(model: ModelData, meshIndex: int, divX: int, divY: int, divZ: int)` → `AnimLattice`；[绑定实现 L36](../../../../src/modules/animation/AnimationModelImport.cpp#L36)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
