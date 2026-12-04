# animation：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## AnimClip

- `getSampleRate()` → `float`；[绑定实现 L117](../../../../src/modules/animation/AnimationClipBindings.cpp#L117)。

## AnimLattice

- `bindModel(model: ModelData, meshIndex: int)` → `void`；[绑定实现 L890](../../../../src/modules/animation/Animation.cpp#L890)。
- `bindPositionsFromArray(arr: Array<dynamic>)` → `void`；[绑定实现 L892](../../../../src/modules/animation/Animation.cpp#L892)。
- `clearBind()` → `void`；[绑定实现 L894](../../../../src/modules/animation/Animation.cpp#L894)。
- `getDeformedNormals()` → `Array<dynamic>`；[绑定实现 L915](../../../../src/modules/animation/Animation.cpp#L915)。
- `getDeformedPositionX(vertexIndex: int)` → `float`；[绑定实现 L911](../../../../src/modules/animation/Animation.cpp#L911)。
- `getDeformedPositionY(vertexIndex: int)` → `float`；[绑定实现 L912](../../../../src/modules/animation/Animation.cpp#L912)。
- `getDeformedPositionZ(vertexIndex: int)` → `float`；[绑定实现 L913](../../../../src/modules/animation/Animation.cpp#L913)。
- `getDeformedPositions()` → `Array<dynamic>`；[绑定实现 L914](../../../../src/modules/animation/Animation.cpp#L914)。
- `getPointOffsetX(ix: int, iy: int, iz: int)` → `float`；[绑定实现 L886](../../../../src/modules/animation/Animation.cpp#L886)。
- `getPointOffsetY(ix: int, iy: int, iz: int)` → `float`；[绑定实现 L887](../../../../src/modules/animation/Animation.cpp#L887)。
- `getPointOffsetZ(ix: int, iy: int, iz: int)` → `float`；[绑定实现 L888](../../../../src/modules/animation/Animation.cpp#L888)。
- `getPointScaleX(ix: int, iy: int, iz: int)` → `float`；[绑定实现 L883](../../../../src/modules/animation/Animation.cpp#L883)。
- `getPointScaleY(ix: int, iy: int, iz: int)` → `float`；[绑定实现 L884](../../../../src/modules/animation/Animation.cpp#L884)。
- `getPointScaleZ(ix: int, iy: int, iz: int)` → `float`；[绑定实现 L885](../../../../src/modules/animation/Animation.cpp#L885)。
- `hasDeformedNormals()` → `bool`；[绑定实现 L910](../../../../src/modules/animation/Animation.cpp#L910)。
- `hasDeformedPositions()` → `bool`；[绑定实现 L909](../../../../src/modules/animation/Animation.cpp#L909)。
- `updateDeformedNormalsFromArray(posArr: Array<dynamic>, nrmArr: Array<dynamic>)` → `bool`；[绑定实现 L905](../../../../src/modules/animation/Animation.cpp#L905)。
- `updateDeformedPositions(inPosXYZ: Array<dynamic>)` → `bool`；[绑定实现 L899](../../../../src/modules/animation/Animation.cpp#L899)。
- `updateDeformedPositionsFromArray(arr: Array<dynamic>)` → `bool`；[绑定实现 L902](../../../../src/modules/animation/Animation.cpp#L902)。

## AnimPlayer

- `getTime()` → `float`；[绑定实现 L64](../../../../src/modules/animation/AnimationPlayerBindings.cpp#L64)。
- `isPlaying()` → `bool`；[绑定实现 L67](../../../../src/modules/animation/AnimationPlayerBindings.cpp#L67)。

## AnimPose

- `getLocalPositionX(boneIndex: int)` → `float`；[绑定实现 L775](../../../../src/modules/animation/Animation.cpp#L775)。
- `getLocalPositionY(boneIndex: int)` → `float`；[绑定实现 L776](../../../../src/modules/animation/Animation.cpp#L776)。
- `getLocalPositionZ(boneIndex: int)` → `float`；[绑定实现 L777](../../../../src/modules/animation/Animation.cpp#L777)。
- `getLocalRotationW(boneIndex: int)` → `float`；[绑定实现 L781](../../../../src/modules/animation/Animation.cpp#L781)。
- `getLocalRotationX(boneIndex: int)` → `float`；[绑定实现 L778](../../../../src/modules/animation/Animation.cpp#L778)。
- `getLocalRotationY(boneIndex: int)` → `float`；[绑定实现 L779](../../../../src/modules/animation/Animation.cpp#L779)。
- `getLocalRotationZ(boneIndex: int)` → `float`；[绑定实现 L780](../../../../src/modules/animation/Animation.cpp#L780)。
- `getLocalScaleX(boneIndex: int)` → `float`；[绑定实现 L782](../../../../src/modules/animation/Animation.cpp#L782)。
- `getLocalScaleY(boneIndex: int)` → `float`；[绑定实现 L783](../../../../src/modules/animation/Animation.cpp#L783)。
- `getLocalScaleZ(boneIndex: int)` → `float`；[绑定实现 L784](../../../../src/modules/animation/Animation.cpp#L784)。
- `setLocalRotation(boneIndex: int, x: float, y: float, z: float, w: float)` → `void`；[绑定实现 L773](../../../../src/modules/animation/Animation.cpp#L773)。
- `setLocalScale(boneIndex: int, x: float, y: float, z: float)` → `void`；[绑定实现 L774](../../../../src/modules/animation/Animation.cpp#L774)。

## AnimSkin

- `getInfluenceCount()` → `int`；[绑定实现 L833](../../../../src/modules/animation/Animation.cpp#L833)。
- `getSkinnedPositionY(vertexIndex: int)` → `float`；[绑定实现 L850](../../../../src/modules/animation/Animation.cpp#L850)。
- `getSkinnedPositionZ(vertexIndex: int)` → `float`；[绑定实现 L851](../../../../src/modules/animation/Animation.cpp#L851)。

## AnimStateMachine

- `getBool(name: string)` → `bool`；[绑定实现 L969](../../../../src/modules/animation/Animation.cpp#L969)。
- `getCurrentState()` → `string`；[绑定实现 L958](../../../../src/modules/animation/Animation.cpp#L958)。
- `getFloat(name: string)` → `float`；[绑定实现 L967](../../../../src/modules/animation/Animation.cpp#L967)。
- `getStateCount()` → `int`；[绑定实现 L959](../../../../src/modules/animation/Animation.cpp#L959)。
- `getStateTime()` → `float`；[绑定实现 L973](../../../../src/modules/animation/Animation.cpp#L973)。
- `hasState(name: string)` → `bool`；[绑定实现 L954](../../../../src/modules/animation/Animation.cpp#L954)。
- `isBlending()` → `bool`；[绑定实现 L974](../../../../src/modules/animation/Animation.cpp#L974)。
- `resetTrigger(name: string)` → `void`；[绑定实现 L971](../../../../src/modules/animation/Animation.cpp#L971)。
- `setHasExitTime(transitionId: int, enabled: bool)` → `void`；[绑定实现 L965](../../../../src/modules/animation/Animation.cpp#L965)。

## AnimTrail

- `getColorA()` → `float`；[绑定实现 L1105](../../../../src/modules/animation/Animation.cpp#L1105)。
- `getColorB()` → `float`；[绑定实现 L1104](../../../../src/modules/animation/Animation.cpp#L1104)。
- `getColorG()` → `float`；[绑定实现 L1103](../../../../src/modules/animation/Animation.cpp#L1103)。
- `getColorR()` → `float`；[绑定实现 L1102](../../../../src/modules/animation/Animation.cpp#L1102)。
- `getDrawOffsetX()` → `float`；[绑定实现 L1114](../../../../src/modules/animation/Animation.cpp#L1114)。
- `getDrawOffsetY()` → `float`；[绑定实现 L1115](../../../../src/modules/animation/Animation.cpp#L1115)。
- `getDrawScaleX()` → `float`；[绑定实现 L1111](../../../../src/modules/animation/Animation.cpp#L1111)。
- `getDrawScaleY()` → `float`；[绑定实现 L1112](../../../../src/modules/animation/Animation.cpp#L1112)。
- `getPointX(index: int)` → `float`；[绑定实现 L1123](../../../../src/modules/animation/Animation.cpp#L1123)。
- `getPointY(index: int)` → `float`；[绑定实现 L1124](../../../../src/modules/animation/Animation.cpp#L1124)。
- `getPointZ(index: int)` → `float`；[绑定实现 L1125](../../../../src/modules/animation/Animation.cpp#L1125)。

## DynamicBoneSolver

- `setColliderCenter(index: int, x: float, y: float, z: float)` → `void`；[绑定实现 L1064](../../../../src/modules/animation/Animation.cpp#L1064)。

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

- `getAtlas()` → `SpineAtlas`；[绑定实现 L1292](../../../../src/modules/animation/Animation.cpp#L1292)。
- `getDrawSlotHeight(index: int)` → `float`；[绑定实现 L1330](../../../../src/modules/animation/Animation.cpp#L1330)。
- `getDrawSlotRegion(index: int)` → `string`；[绑定实现 L1332](../../../../src/modules/animation/Animation.cpp#L1332)。
- `getDrawSlotRotation(index: int)` → `float`；[绑定实现 L1331](../../../../src/modules/animation/Animation.cpp#L1331)。
- `getDrawSlotWidth(index: int)` → `float`；[绑定实现 L1329](../../../../src/modules/animation/Animation.cpp#L1329)。
- `getDrawSlotY(index: int)` → `float`；[绑定实现 L1328](../../../../src/modules/animation/Animation.cpp#L1328)。
- `getFlipY()` → `bool`；[绑定实现 L1307](../../../../src/modules/animation/Animation.cpp#L1307)。
- `getPageTexture(pageIndex: int)` → `Texture`；[绑定实现 L1295](../../../../src/modules/animation/Animation.cpp#L1295)。
- `getScaleX()` → `float`；[绑定实现 L1312](../../../../src/modules/animation/Animation.cpp#L1312)。
- `getScaleY()` → `float`；[绑定实现 L1313](../../../../src/modules/animation/Animation.cpp#L1313)。
- `getTime()` → `float`；[绑定实现 L1303](../../../../src/modules/animation/Animation.cpp#L1303)。
- `isPlaying()` → `bool`；[绑定实现 L1317](../../../../src/modules/animation/Animation.cpp#L1317)。

## SpineAtlas

- `getPageCount()` → `int`；[绑定实现 L1228](../../../../src/modules/animation/Animation.cpp#L1228)。
- `getPageHeight(pageIndex: int)` → `int`；[绑定实现 L1231](../../../../src/modules/animation/Animation.cpp#L1231)。
- `getPageName(pageIndex: int)` → `string`；[绑定实现 L1229](../../../../src/modules/animation/Animation.cpp#L1229)。
- `getPageWidth(pageIndex: int)` → `int`；[绑定实现 L1230](../../../../src/modules/animation/Animation.cpp#L1230)。
- `getRegionCount()` → `int`；[绑定实现 L1232](../../../../src/modules/animation/Animation.cpp#L1232)。
- `getRegionHeight(index: int)` → `int`；[绑定实现 L1239](../../../../src/modules/animation/Animation.cpp#L1239)。
- `getRegionName(index: int)` → `string`；[绑定实现 L1234](../../../../src/modules/animation/Animation.cpp#L1234)。
- `getRegionPage(index: int)` → `int`；[绑定实现 L1235](../../../../src/modules/animation/Animation.cpp#L1235)。
- `getRegionRotate(index: int)` → `bool`；[绑定实现 L1240](../../../../src/modules/animation/Animation.cpp#L1240)。
- `getRegionWidth(index: int)` → `int`；[绑定实现 L1238](../../../../src/modules/animation/Animation.cpp#L1238)。
- `getRegionX(index: int)` → `int`；[绑定实现 L1236](../../../../src/modules/animation/Animation.cpp#L1236)。
- `getRegionY(index: int)` → `int`；[绑定实现 L1237](../../../../src/modules/animation/Animation.cpp#L1237)。

## SpineSkeleton

- `getBoneWorldRotation(index: int)` → `float`；[绑定实现 L1283](../../../../src/modules/animation/Animation.cpp#L1283)。
- `getBoneWorldX(index: int)` → `float`；[绑定实现 L1281](../../../../src/modules/animation/Animation.cpp#L1281)。
- `getBoneWorldY(index: int)` → `float`；[绑定实现 L1282](../../../../src/modules/animation/Animation.cpp#L1282)。
- `getData()` → `SpineSkeletonData`；[绑定实现 L1275](../../../../src/modules/animation/Animation.cpp#L1275)。
- `setSlotAttachmentName(slotIndex: int, name: string)` → `void`；[绑定实现 L1286](../../../../src/modules/animation/Animation.cpp#L1286)。

## SpineSkeletonData

- `findSkin(name: string)` → `int`；[绑定实现 L1265](../../../../src/modules/animation/Animation.cpp#L1265)。
- `getAnimationCount()` → `int`；[绑定实现 L1267](../../../../src/modules/animation/Animation.cpp#L1267)。
- `getAnimationName(index: int)` → `string`；[绑定实现 L1269](../../../../src/modules/animation/Animation.cpp#L1269)。
- `getBoneParent(index: int)` → `int`；[绑定实现 L1259](../../../../src/modules/animation/Animation.cpp#L1259)。
- `getSkinCount()` → `int`；[绑定实现 L1264](../../../../src/modules/animation/Animation.cpp#L1264)。
- `getSkinName(index: int)` → `string`；[绑定实现 L1266](../../../../src/modules/animation/Animation.cpp#L1266)。
- `getSlotBone(index: int)` → `int`；[绑定实现 L1263](../../../../src/modules/animation/Animation.cpp#L1263)。
- `getSlotName(index: int)` → `string`；[绑定实现 L1262](../../../../src/modules/animation/Animation.cpp#L1262)。
- `getSpineVersion()` → `string`；[绑定实现 L1255](../../../../src/modules/animation/Animation.cpp#L1255)。

## SpriteAnim

- `getBoundQuad()` → `Quad`；[绑定实现 L1211](../../../../src/modules/animation/Animation.cpp#L1211)。
- `getClipFrame()` → `int`；[绑定实现 L1207](../../../../src/modules/animation/Animation.cpp#L1207)。
- `getTime()` → `float`；[绑定实现 L1197](../../../../src/modules/animation/Animation.cpp#L1197)。
- `isPlaying()` → `bool`；[绑定实现 L1200](../../../../src/modules/animation/Animation.cpp#L1200)。
- `unbindQuad()` → `void`；[绑定实现 L1210](../../../../src/modules/animation/Animation.cpp#L1210)。

## SpriteClip

- `getFrameDuration(index: int)` → `float`；[绑定实现 L1168](../../../../src/modules/animation/Animation.cpp#L1168)。

## 接收者见绑定源码

- `newLatticeFromModel(model: ModelData, meshIndex: int, divX: int, divY: int, divZ: int)` → `AnimLattice`；[绑定实现 L36](../../../../src/modules/animation/AnimationModelImport.cpp#L36)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
