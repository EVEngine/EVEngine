# ui_editor：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## UiThemeEditor

- `getColorA(path: string)` → `dynamic`；[绑定实现 L349](../../../../src/modules/ui/editor/UiEditorModule.cpp#L349)。
- `getColorB(path: string)` → `dynamic`；[绑定实现 L346](../../../../src/modules/ui/editor/UiEditorModule.cpp#L346)。
- `getColorG(path: string)` → `dynamic`；[绑定实现 L343](../../../../src/modules/ui/editor/UiEditorModule.cpp#L343)。
- `getColorR(path: string)` → `dynamic`；[绑定实现 L340](../../../../src/modules/ui/editor/UiEditorModule.cpp#L340)。
- `getFloat(path: string)` → `dynamic`；[绑定实现 L352](../../../../src/modules/ui/editor/UiEditorModule.cpp#L352)。
- `getState()` → `dynamic`；[绑定实现 L356](../../../../src/modules/ui/editor/UiEditorModule.cpp#L356)。
- `getThemeActive(index: int)` → `dynamic`；[绑定实现 L337](../../../../src/modules/ui/editor/UiEditorModule.cpp#L337)。
- `getThemeId(index: int)` → `dynamic`；[绑定实现 L328](../../../../src/modules/ui/editor/UiEditorModule.cpp#L328)。
- `getThemeName(index: int)` → `dynamic`；[绑定实现 L331](../../../../src/modules/ui/editor/UiEditorModule.cpp#L331)。
- `getThemeSelected(index: int)` → `dynamic`；[绑定实现 L334](../../../../src/modules/ui/editor/UiEditorModule.cpp#L334)。
- `resetSelectedToBase()` → `dynamic`；[绑定实现 L294](../../../../src/modules/ui/editor/UiEditorModule.cpp#L294)。
- `selectTheme(id: string)` → `dynamic`；[绑定实现 L275](../../../../src/modules/ui/editor/UiEditorModule.cpp#L275)。
- `setActiveSelected()` → `dynamic`；[绑定实现 L291](../../../../src/modules/ui/editor/UiEditorModule.cpp#L291)。
- `setColor(path: string, r: float, g: float, b: float, a: float)` → `dynamic`；[绑定实现 L298](../../../../src/modules/ui/editor/UiEditorModule.cpp#L298)。
- `setFloat(path: string, value: float)` → `dynamic`；[绑定实现 L306](../../../../src/modules/ui/editor/UiEditorModule.cpp#L306)。

## 接收者见绑定源码

- `mountWorkspaceShell(uiModule: UI, workspace: EditorWorkspace, hostName: string)` → `dynamic`；[绑定实现 L55](../../../../src/modules/ui/editor/WorkspaceLayoutShellBindings.cpp#L55)。
- `panelsInRegion(workspace: EditorWorkspace, region: string)` → `dynamic`；[绑定实现 L60](../../../../src/modules/ui/editor/WorkspaceLayoutShellBindings.cpp#L60)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
