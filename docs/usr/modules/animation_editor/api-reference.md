# animation_editor：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## AnimationClipEditor

- `deleteSelectedKey()` → `dynamic`；[绑定实现 L142](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L142)。
- `getBoneCount()` → `dynamic`；[绑定实现 L214](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L214)。
- `getBoneName(index: int)` → `dynamic`；[绑定实现 L215](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L215)。
- `getBoneParent(index: int)` → `dynamic`；[绑定实现 L216](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L216)。
- `getDuration()` → `dynamic`；[绑定实现 L178](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L178)。
- `getEventCount()` → `dynamic`；[绑定实现 L241](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L241)。
- `getEventName(index: int)` → `dynamic`；[绑定实现 L247](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L247)。
- `getEventX(index: int)` → `dynamic`；[绑定实现 L244](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L244)。
- `getKeyCount()` → `dynamic`；[绑定实现 L229](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L229)。
- `getKeySelected(index: int)` → `dynamic`；[绑定实现 L238](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L238)。
- `getKeyX(index: int)` → `dynamic`；[绑定实现 L232](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L232)。
- `getKeyY(index: int)` → `dynamic`；[绑定实现 L235](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L235)。
- `getLayoutHeight()` → `dynamic`；[绑定实现 L191](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L191)。
- `getLayoutWidth()` → `dynamic`；[绑定实现 L188](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L188)。
- `getLoop()` → `dynamic`；[绑定实现 L184](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L184)。
- `getPlayhead()` → `dynamic`；[绑定实现 L185](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L185)。
- `getPlayheadX()` → `dynamic`；[绑定实现 L194](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L194)。
- `getPrimitiveB(index: int)` → `dynamic`；[绑定实现 L280](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L280)。
- `getPrimitiveCount()` → `dynamic`；[绑定实现 L250](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L250)。
- `getPrimitiveDirX(index: int)` → `dynamic`；[绑定实现 L262](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L262)。
- `getPrimitiveDirY(index: int)` → `dynamic`；[绑定实现 L265](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L265)。
- `getPrimitiveG(index: int)` → `dynamic`；[绑定实现 L277](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L277)。
- `getPrimitiveKind(index: int)` → `dynamic`；[绑定实现 L253](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L253)。
- `getPrimitiveLength(index: int)` → `dynamic`；[绑定实现 L268](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L268)。
- `getPrimitiveR(index: int)` → `dynamic`；[绑定实现 L274](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L274)。
- `getPrimitiveRadius(index: int)` → `dynamic`；[绑定实现 L271](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L271)。
- `getPrimitiveX(index: int)` → `dynamic`；[绑定实现 L256](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L256)。
- `getPrimitiveY(index: int)` → `dynamic`；[绑定实现 L259](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L259)。
- `getSampleRate()` → `dynamic`；[绑定实现 L181](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L181)。
- `getSelectedBone()` → `dynamic`；[绑定实现 L197](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L197)。
- `getSelectedKeyTime()` → `dynamic`；[绑定实现 L204](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L204)。
- `getSelectedMaskWeight()` → `dynamic`；[绑定实现 L200](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L200)。
- `getSelectedPositionX()` → `dynamic`；[绑定实现 L205](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L205)。
- `getSelectedPositionY()` → `dynamic`；[绑定实现 L206](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L206)。
- `getSelectedPositionZ()` → `dynamic`；[绑定实现 L207](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L207)。
- `getSelectedRotationX()` → `dynamic`；[绑定实现 L208](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L208)。
- `getSelectedRotationY()` → `dynamic`；[绑定实现 L209](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L209)。
- `getSelectedRotationZ()` → `dynamic`；[绑定实现 L210](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L210)。
- `getSelectedScaleX()` → `dynamic`；[绑定实现 L211](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L211)。
- `getSelectedScaleY()` → `dynamic`；[绑定实现 L212](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L212)。
- `getSelectedScaleZ()` → `dynamic`；[绑定实现 L213](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L213)。
- `getTrackBone(index: int)` → `dynamic`；[绑定实现 L220](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L220)。
- `getTrackCount()` → `dynamic`；[绑定实现 L217](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L217)。
- `getTrackId(index: int)` → `dynamic`；[绑定实现 L223](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L223)。
- `getTrackSelected(index: int)` → `dynamic`；[绑定实现 L226](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L226)。
- `hasSelectedKey()` → `dynamic`；[绑定实现 L203](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L203)。
- `isPlaying()` → `dynamic`；[绑定实现 L177](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L177)。
- `keySelectedBone()` → `dynamic`；[绑定实现 L138](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L138)。
- `moveSelectedKey(time: float)` → `dynamic`；[绑定实现 L134](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L134)。
- `pause()` → `dynamic`；[绑定实现 L163](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L163)。
- `play()` → `dynamic`；[绑定实现 L160](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L160)。
- `pointerDown(x: float, y: float)` → `dynamic`；[绑定实现 L110](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L110)。
- `seekSeconds(seconds: float)` → `dynamic`；[绑定实现 L106](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L106)。
- `seekX(x: float)` → `dynamic`；[绑定实现 L103](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L103)。
- `selectBone(bone: string)` → `dynamic`；[绑定实现 L114](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L114)。
- `setDuration(duration: float)` → `dynamic`；[绑定实现 L122](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L122)。
- `setLoop(loop: bool)` → `dynamic`；[绑定实现 L130](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L130)。
- `setMaskWeight(weight: float)` → `dynamic`；[绑定实现 L118](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L118)。
- `setSampleRate(sampleRate: float)` → `dynamic`；[绑定实现 L126](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L126)。
- `setSelectedPosition(x: float, y: float, z: float)` → `dynamic`；[绑定实现 L146](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L146)。
- `setSelectedRotation(x: float, y: float, z: float)` → `dynamic`；[绑定实现 L150](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L150)。
- `setSelectedScale(x: float, y: float, z: float)` → `dynamic`；[绑定实现 L154](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L154)。
- `setViewport(width: float, rowHeight: float, labelWidth: float)` → `dynamic`；[绑定实现 L98](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L98)。
- `stop()` → `dynamic`；[绑定实现 L166](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L166)。
- `update(deltaSeconds: float)` → `dynamic`；[绑定实现 L172](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L172)。
- `writeRuntimeClip(clip: AnimClip, skeleton: AnimSkeleton)` → `dynamic`；[绑定实现 L92](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L92)。

## AnimationRetargetEditor

- `bakeInto(clip: AnimClip)` → `dynamic`；[绑定实现 L70](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L70)。
- `getComparisonReports()` → `dynamic`；[绑定实现 L74](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L74)。
- `prepare(source: AnimSkeleton, target: AnimSkeleton, clip: AnimClip, profile: AnimRetargetProfile)` → `dynamic`；[绑定实现 L53](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L53)。
- `sampleComparison(seconds: float, source: AnimPose, target: AnimPose)` → `dynamic`；[绑定实现 L65](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L65)。
- `setProfile(profile: AnimRetargetProfile)` → `dynamic`；[绑定实现 L60](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L60)。

## ControlRigEditor

- `addControl(id: string, parent: string, x: float, y: float, z: float)` → `dynamic`；[绑定实现 L142](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L142)。
- `bakeInto(clip: AnimClip, rate: float)` → `dynamic`；[绑定实现 L72](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L72)。
- `copyPose(pose: AnimPose)` → `dynamic`；[绑定实现 L66](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L66)。
- `deleteKey(id: string)` → `dynamic`；[绑定实现 L82](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L82)。
- `disableAutomation()` → `dynamic`；[绑定实现 L54](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L54)。
- `enableAutomation()` → `dynamic`；[绑定实现 L51](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L51)。
- `exportJson()` → `dynamic`；[绑定实现 L114](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L114)。
- `getControlCount()` → `int`；[绑定实现 L102](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L102)。
- `getControlId(index: int)` → `string`；[绑定实现 L107](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L107)。
- `getControlLocal(index: int)` → `dynamic`；[绑定实现 L98](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L98)。
- `getControlWorld(index: int)` → `dynamic`；[绑定实现 L94](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L94)。
- `getDocument()` → `dynamic`；[绑定实现 L103](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L103)。
- `getDuration()` → `dynamic`；[绑定实现 L109](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L109)。
- `getRevision()` → `dynamic`；[绑定实现 L50](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L50)。
- `getTime()` → `dynamic`；[绑定实现 L108](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L108)。
- `importJson(text: string)` → `dynamic`；[绑定实现 L121](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L121)。
- `initialize(skeleton: AnimSkeleton)` → `dynamic`；[绑定实现 L46](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L46)。
- `keyFromPose(pose: AnimPose)` → `dynamic`；[绑定实现 L69](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L69)。
- `moveControl(index: int, x: float, y: float, z: float, key: bool)` → `dynamic`；[绑定实现 L85](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L85)。
- `previewMoveControl(index: int, x: float, y: float, z: float)` → `dynamic`；[绑定实现 L88](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L88)。
- `redo()` → `dynamic`；[绑定实现 L63](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L63)。
- `removeControl(id: string)` → `dynamic`；[绑定实现 L158](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L158)。
- `removeNode(id: string)` → `dynamic`；[绑定实现 L250](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L250)。
- `reparent(id: string, parent: string)` → `dynamic`；[绑定实现 L91](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L91)。
- `seek(time: float)` → `dynamic`；[绑定实现 L57](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L57)。
- `setControl(id: string, x: float, y: float, z: float, qx: float, qy: float, qz: float, qw: float, scale: float, key: bool)` → `dynamic`；[绑定实现 L75](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L75)。
- `setLimitsJson(id: string, text: string)` → `dynamic`；[绑定实现 L128](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L128)。
- `setNode(id: string, kind: string, control: string, bone: string, middle: string, tip: string, after: string, weight: float)` → `dynamic`；[绑定实现 L169](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L169)。
- `setNodeTipRotationWeight(id: string, weight: float)` → `dynamic`；[绑定实现 L240](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L240)。
- `setSolverNodeJson(json: string)` → `dynamic`；[绑定实现 L206](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L206)。
- `solveDiagnostics()` → `dynamic`；[绑定实现 L110](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L110)。
- `undo()` → `dynamic`；[绑定实现 L60](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L60)。

## 接收者见绑定源码

- `createRetargetEditor()` → `dynamic`；[绑定实现 L50](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L50)。
- `createRig(id: string)` → `dynamic`；[绑定实现 L43](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L43)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
