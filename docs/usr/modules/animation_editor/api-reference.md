# animation_editor：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## AnimationClipEditor

- `deleteSelectedKey()` → `dynamic`；[绑定实现 L102](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L102)。
- `getBoneCount()` → `dynamic`；[绑定实现 L174](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L174)。
- `getBoneName(index: int)` → `dynamic`；[绑定实现 L175](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L175)。
- `getBoneParent(index: int)` → `dynamic`；[绑定实现 L176](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L176)。
- `getDuration()` → `dynamic`；[绑定实现 L138](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L138)。
- `getEventCount()` → `dynamic`；[绑定实现 L201](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L201)。
- `getEventName(index: int)` → `dynamic`；[绑定实现 L207](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L207)。
- `getEventX(index: int)` → `dynamic`；[绑定实现 L204](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L204)。
- `getKeyCount()` → `dynamic`；[绑定实现 L189](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L189)。
- `getKeySelected(index: int)` → `dynamic`；[绑定实现 L198](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L198)。
- `getKeyX(index: int)` → `dynamic`；[绑定实现 L192](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L192)。
- `getKeyY(index: int)` → `dynamic`；[绑定实现 L195](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L195)。
- `getLayoutHeight()` → `dynamic`；[绑定实现 L151](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L151)。
- `getLayoutWidth()` → `dynamic`；[绑定实现 L148](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L148)。
- `getLoop()` → `dynamic`；[绑定实现 L144](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L144)。
- `getPlayhead()` → `dynamic`；[绑定实现 L145](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L145)。
- `getPlayheadX()` → `dynamic`；[绑定实现 L154](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L154)。
- `getPrimitiveB(index: int)` → `dynamic`；[绑定实现 L240](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L240)。
- `getPrimitiveCount()` → `dynamic`；[绑定实现 L210](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L210)。
- `getPrimitiveDirX(index: int)` → `dynamic`；[绑定实现 L222](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L222)。
- `getPrimitiveDirY(index: int)` → `dynamic`；[绑定实现 L225](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L225)。
- `getPrimitiveG(index: int)` → `dynamic`；[绑定实现 L237](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L237)。
- `getPrimitiveKind(index: int)` → `dynamic`；[绑定实现 L213](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L213)。
- `getPrimitiveLength(index: int)` → `dynamic`；[绑定实现 L228](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L228)。
- `getPrimitiveR(index: int)` → `dynamic`；[绑定实现 L234](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L234)。
- `getPrimitiveRadius(index: int)` → `dynamic`；[绑定实现 L231](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L231)。
- `getPrimitiveX(index: int)` → `dynamic`；[绑定实现 L216](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L216)。
- `getPrimitiveY(index: int)` → `dynamic`；[绑定实现 L219](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L219)。
- `getSampleRate()` → `dynamic`；[绑定实现 L141](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L141)。
- `getSelectedBone()` → `dynamic`；[绑定实现 L157](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L157)。
- `getSelectedKeyTime()` → `dynamic`；[绑定实现 L164](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L164)。
- `getSelectedMaskWeight()` → `dynamic`；[绑定实现 L160](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L160)。
- `getSelectedPositionX()` → `dynamic`；[绑定实现 L165](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L165)。
- `getSelectedPositionY()` → `dynamic`；[绑定实现 L166](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L166)。
- `getSelectedPositionZ()` → `dynamic`；[绑定实现 L167](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L167)。
- `getSelectedRotationX()` → `dynamic`；[绑定实现 L168](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L168)。
- `getSelectedRotationY()` → `dynamic`；[绑定实现 L169](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L169)。
- `getSelectedRotationZ()` → `dynamic`；[绑定实现 L170](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L170)。
- `getSelectedScaleX()` → `dynamic`；[绑定实现 L171](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L171)。
- `getSelectedScaleY()` → `dynamic`；[绑定实现 L172](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L172)。
- `getSelectedScaleZ()` → `dynamic`；[绑定实现 L173](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L173)。
- `getTrackBone(index: int)` → `dynamic`；[绑定实现 L180](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L180)。
- `getTrackCount()` → `dynamic`；[绑定实现 L177](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L177)。
- `getTrackId(index: int)` → `dynamic`；[绑定实现 L183](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L183)。
- `getTrackSelected(index: int)` → `dynamic`；[绑定实现 L186](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L186)。
- `hasSelectedKey()` → `dynamic`；[绑定实现 L163](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L163)。
- `isPlaying()` → `dynamic`；[绑定实现 L137](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L137)。
- `keySelectedBone()` → `dynamic`；[绑定实现 L98](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L98)。
- `moveSelectedKey(time: float)` → `dynamic`；[绑定实现 L94](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L94)。
- `pause()` → `dynamic`；[绑定实现 L123](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L123)。
- `play()` → `dynamic`；[绑定实现 L120](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L120)。
- `pointerDown(x: float, y: float)` → `dynamic`；[绑定实现 L70](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L70)。
- `seekSeconds(seconds: float)` → `dynamic`；[绑定实现 L66](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L66)。
- `seekX(x: float)` → `dynamic`；[绑定实现 L63](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L63)。
- `selectBone(bone: string)` → `dynamic`；[绑定实现 L74](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L74)。
- `setDuration(duration: float)` → `dynamic`；[绑定实现 L82](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L82)。
- `setLoop(loop: bool)` → `dynamic`；[绑定实现 L90](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L90)。
- `setMaskWeight(weight: float)` → `dynamic`；[绑定实现 L78](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L78)。
- `setSampleRate(sampleRate: float)` → `dynamic`；[绑定实现 L86](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L86)。
- `setSelectedPosition(x: float, y: float, z: float)` → `dynamic`；[绑定实现 L106](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L106)。
- `setSelectedRotation(x: float, y: float, z: float)` → `dynamic`；[绑定实现 L110](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L110)。
- `setSelectedScale(x: float, y: float, z: float)` → `dynamic`；[绑定实现 L114](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L114)。
- `setViewport(width: float, rowHeight: float, labelWidth: float)` → `dynamic`；[绑定实现 L58](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L58)。
- `stop()` → `dynamic`；[绑定实现 L126](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L126)。
- `update(deltaSeconds: float)` → `dynamic`；[绑定实现 L132](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L132)。
- `writeRuntimeClip(clip: AnimClip, skeleton: AnimSkeleton)` → `dynamic`；[绑定实现 L52](../../../../src/modules/animation/editor/AnimationClipEditorScriptBindings.cpp#L52)。

## ControlRigEditor

- `addControl(id: string, parent: string, x: float, y: float, z: float)` → `dynamic`；[绑定实现 L138](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L138)。
- `bakeInto(clip: AnimClip, rate: float)` → `dynamic`；[绑定实现 L72](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L72)。
- `copyPose(pose: AnimPose)` → `dynamic`；[绑定实现 L66](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L66)。
- `deleteKey(id: string)` → `dynamic`；[绑定实现 L82](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L82)。
- `disableAutomation()` → `dynamic`；[绑定实现 L54](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L54)。
- `enableAutomation()` → `dynamic`；[绑定实现 L51](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L51)。
- `exportJson()` → `dynamic`；[绑定实现 L110](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L110)。
- `getControlCount()` → `int`；[绑定实现 L102](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L102)。
- `getControlId(index: int)` → `string`；[绑定实现 L107](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L107)。
- `getControlLocal(index: int)` → `dynamic`；[绑定实现 L98](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L98)。
- `getControlWorld(index: int)` → `dynamic`；[绑定实现 L94](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L94)。
- `getDocument()` → `dynamic`；[绑定实现 L103](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L103)。
- `getDuration()` → `dynamic`；[绑定实现 L109](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L109)。
- `getRevision()` → `dynamic`；[绑定实现 L50](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L50)。
- `getTime()` → `dynamic`；[绑定实现 L108](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L108)。
- `importJson(text: string)` → `dynamic`；[绑定实现 L117](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L117)。
- `initialize(skeleton: AnimSkeleton)` → `dynamic`；[绑定实现 L46](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L46)。
- `keyFromPose(pose: AnimPose)` → `dynamic`；[绑定实现 L69](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L69)。
- `moveControl(index: int, x: float, y: float, z: float, key: bool)` → `dynamic`；[绑定实现 L85](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L85)。
- `previewMoveControl(index: int, x: float, y: float, z: float)` → `dynamic`；[绑定实现 L88](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L88)。
- `redo()` → `dynamic`；[绑定实现 L63](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L63)。
- `removeControl(id: string)` → `dynamic`；[绑定实现 L154](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L154)。
- `removeNode(id: string)` → `dynamic`；[绑定实现 L196](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L196)。
- `reparent(id: string, parent: string)` → `dynamic`；[绑定实现 L91](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L91)。
- `seek(time: float)` → `dynamic`；[绑定实现 L57](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L57)。
- `setControl(id: string, x: float, y: float, z: float, qx: float, qy: float, qz: float, qw: float, scale: float, key: bool)` → `dynamic`；[绑定实现 L75](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L75)。
- `setLimitsJson(id: string, text: string)` → `dynamic`；[绑定实现 L124](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L124)。
- `setNode(id: string, kind: string, control: string, bone: string, middle: string, tip: string, after: string, weight: float)` → `dynamic`；[绑定实现 L165](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L165)。
- `undo()` → `dynamic`；[绑定实现 L60](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L60)。

## 接收者见绑定源码

- `createRig(id: string)` → `dynamic`；[绑定实现 L43](../../../../src/modules/animation/editor/ControlRigBindings.cpp#L43)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
