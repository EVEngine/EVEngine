# 材质编辑器（Material Studio）

在启用 `material_editor` 的配置中运行 `eve run examples/material-editor`，可在不同灯光和模型上预览材质。项目可以用引擎提供的 `createMaterialStudio` 创建工作台，在更新阶段调用 `update(dt)`，在绘制阶段调用 `render()`。

仅需编辑数据时，使用 `materialEditor.create(id)` 创建文档。检查返回的 `ok` 后，从 `value` 取出文档。通过 `schema()` 查询属性描述，用 `read(path)` 读取属性。一次交互需修改多个属性时，使用 `patch(table)` 统一校验和提交，作为一条撤销记录。导入失败时保留当前文档与历史。

属性路径、保存与迁移、项目模型导入和自定义预览见 [Material Studio 示例](../../../examples/material-editor/README.md)。
