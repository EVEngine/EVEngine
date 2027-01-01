# 角色文档编辑：avatar_editor

**脚本入口：** `eve.AvatarEditorModule()`；`config.modules` 使用槽位 `"avatarEditor"`。

这是独立卫星模块；配置名、默认槽位和依赖来自 module_manifest，运行时裁剪不需要编辑时可移除。
先启用 manifest 声明的宿主与依赖，创建提供者，再创建目标/会话。具体脚本构造和参数见本章源码参考。

## 任务一：建立可编辑流程

在 Avatar 文档创建 layer、parameter 和 expression，ID 稳定且唯一；选择具体条目再编辑属性。表达式是参数组合，不能直接把编辑器 selection 当游戏角色身份。候选文档验证成功后才更新 runtime。

## 任务二：预览、提交与清理

预览按层排序，使用文档里的位置、大小和颜色绘制矩形。选中状态由对象类别和 ID 共同决定。选择条目不改文档版本；成功编辑或撤销、重做会重建矩形。历史操作删除当前选中条目时清除选中；失败操作保留现有文档和预览。

编辑器预览独立于游戏角色。脚本通过自己的 VM 持有编辑器实例。保存的是版本化文档与逻辑 ID，加载失败保留旧版本。

## 模块接口

Avatar 编辑器借用 Editor 的命令注册能力，并发布 Avatar 自动化目标工厂。命令清理只撤回由本实例在原注册器安装的条目；注册失败也会清理本次已安装的命令。脚本入口为 `eve.AvatarEditorModule().create(id)`，由 VM 持有编辑器。自动化通过 Editor 现有协议访问文档目标。本模块不创建角色 ECS 实体、不保存跨域 Link，也不广播事件。编辑、选择和预览在编辑器线程执行。

## 核对证据

实现：[avatar_editor.cpp](../../../src/modules/avatar/editor/avatar_editor.cpp)。流程与边界测试：[gameplay_composition_graphics_editor_tests.cpp](../../../test/integration/gameplay-composition/gameplay_composition_graphics_editor_tests.cpp)。
先看测试中的 fixture/资源条件，再移植到游戏；没有脚本方法的 C++ 契约不自动可调用。

补充入口见 [绑定参考](avatar_editor/api-reference.md)；通用工作区与撤销见 [Editor](editor.md)。

完整应用：[examples/avatar-document-editor](../../../examples/avatar-document-editor/README.md)。
运行 `eve run examples/avatar-document-editor`；先沿 main.nut 的初始化、交互和清理顺序看调用，
再修改资源/文档，不把示例里的 fixture ID 当成项目全局 ID。
