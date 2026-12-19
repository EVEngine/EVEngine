# ui_editor：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## UiThemeEditor

- `getColorA(path: string)` → `dynamic`；[绑定实现 L338](../../../../src/modules/ui/editor/UiEditorModule.cpp#L338)。
- `getColorB(path: string)` → `dynamic`；[绑定实现 L335](../../../../src/modules/ui/editor/UiEditorModule.cpp#L335)。
- `getColorG(path: string)` → `dynamic`；[绑定实现 L332](../../../../src/modules/ui/editor/UiEditorModule.cpp#L332)。
- `getColorR(path: string)` → `dynamic`；[绑定实现 L329](../../../../src/modules/ui/editor/UiEditorModule.cpp#L329)。
- `getFloat(path: string)` → `dynamic`；[绑定实现 L341](../../../../src/modules/ui/editor/UiEditorModule.cpp#L341)。
- `getState()` → `dynamic`；[绑定实现 L345](../../../../src/modules/ui/editor/UiEditorModule.cpp#L345)。
- `getThemeActive(index: int)` → `dynamic`；[绑定实现 L326](../../../../src/modules/ui/editor/UiEditorModule.cpp#L326)。
- `getThemeId(index: int)` → `dynamic`；[绑定实现 L317](../../../../src/modules/ui/editor/UiEditorModule.cpp#L317)。
- `getThemeName(index: int)` → `dynamic`；[绑定实现 L320](../../../../src/modules/ui/editor/UiEditorModule.cpp#L320)。
- `getThemeSelected(index: int)` → `dynamic`；[绑定实现 L323](../../../../src/modules/ui/editor/UiEditorModule.cpp#L323)。
- `resetSelectedToBase()` → `dynamic`；[绑定实现 L283](../../../../src/modules/ui/editor/UiEditorModule.cpp#L283)。
- `selectTheme(id: string)` → `dynamic`；[绑定实现 L264](../../../../src/modules/ui/editor/UiEditorModule.cpp#L264)。
- `setActiveSelected()` → `dynamic`；[绑定实现 L280](../../../../src/modules/ui/editor/UiEditorModule.cpp#L280)。
- `setColor(path: string, r: float, g: float, b: float, a: float)` → `dynamic`；[绑定实现 L287](../../../../src/modules/ui/editor/UiEditorModule.cpp#L287)。
- `setFloat(path: string, value: float)` → `dynamic`；[绑定实现 L295](../../../../src/modules/ui/editor/UiEditorModule.cpp#L295)。

## 接收者见绑定源码

- `mountWorkspaceShell(uiModule: UI, workspace: EditorWorkspace, hostName: string)` → `dynamic`；[绑定实现 L55](../../../../src/modules/ui/editor/WorkspaceLayoutShellBindings.cpp#L55)。
- `panelsInRegion(workspace: EditorWorkspace, region: string)` → `dynamic`；[绑定实现 L60](../../../../src/modules/ui/editor/WorkspaceLayoutShellBindings.cpp#L60)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
