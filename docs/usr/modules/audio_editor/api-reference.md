# audio_editor：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## AudioSourceEditor

- `getBool(path: string)` → `dynamic`；[绑定实现 L182](../../../../src/modules/audio/editor/AudioEditorModule.cpp#L182)。
- `getBucketCount()` → `dynamic`；[绑定实现 L160](../../../../src/modules/audio/editor/AudioEditorModule.cpp#L160)。
- `getBucketMax(index: int)` → `dynamic`；[绑定实现 L167](../../../../src/modules/audio/editor/AudioEditorModule.cpp#L167)。
- `getBucketMin(index: int)` → `dynamic`；[绑定实现 L162](../../../../src/modules/audio/editor/AudioEditorModule.cpp#L162)。
- `getDuration()` → `dynamic`；[绑定实现 L146](../../../../src/modules/audio/editor/AudioEditorModule.cpp#L146)。
- `getFloat(path: string)` → `dynamic`；[绑定实现 L175](../../../../src/modules/audio/editor/AudioEditorModule.cpp#L175)。
- `getLayoutWidth()` → `dynamic`；[绑定实现 L152](../../../../src/modules/audio/editor/AudioEditorModule.cpp#L152)。
- `getLoopEndX()` → `dynamic`；[绑定实现 L158](../../../../src/modules/audio/editor/AudioEditorModule.cpp#L158)。
- `getLoopStartX()` → `dynamic`；[绑定实现 L156](../../../../src/modules/audio/editor/AudioEditorModule.cpp#L156)。
- `getPlayhead()` → `dynamic`；[绑定实现 L149](../../../../src/modules/audio/editor/AudioEditorModule.cpp#L149)。
- `getPlayheadX()` → `dynamic`；[绑定实现 L154](../../../../src/modules/audio/editor/AudioEditorModule.cpp#L154)。
- `getString(path: string)` → `dynamic`；[绑定实现 L188](../../../../src/modules/audio/editor/AudioEditorModule.cpp#L188)。
- `getTransportState()` → `dynamic`；[绑定实现 L172](../../../../src/modules/audio/editor/AudioEditorModule.cpp#L172)。
- `isPlaying()` → `dynamic`；[绑定实现 L145](../../../../src/modules/audio/editor/AudioEditorModule.cpp#L145)。
- `pause()` → `dynamic`；[绑定实现 L130](../../../../src/modules/audio/editor/AudioEditorModule.cpp#L130)。
- `seekSeconds(seconds: float)` → `dynamic`；[绑定实现 L113](../../../../src/modules/audio/editor/AudioEditorModule.cpp#L113)。
- `seekX(x: float)` → `dynamic`；[绑定实现 L110](../../../../src/modules/audio/editor/AudioEditorModule.cpp#L110)。
- `setBool(path: string, value: bool)` → `dynamic`；[绑定实现 L122](../../../../src/modules/audio/editor/AudioEditorModule.cpp#L122)。
- `setFloat(path: string, value: float)` → `dynamic`；[绑定实现 L117](../../../../src/modules/audio/editor/AudioEditorModule.cpp#L117)。
- `setViewportWidth(width: float)` → `dynamic`；[绑定实现 L106](../../../../src/modules/audio/editor/AudioEditorModule.cpp#L106)。
- `stop()` → `dynamic`；[绑定实现 L133](../../../../src/modules/audio/editor/AudioEditorModule.cpp#L133)。
- `update(deltaSeconds: float)` → `dynamic`；[绑定实现 L136](../../../../src/modules/audio/editor/AudioEditorModule.cpp#L136)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
