# model3d：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## ModelData

- `empty()` → `bool`；[绑定实现 L211](../../../../src/modules/model3d/Model3D.cpp#L211)。
- `getFaceCount(meshIndex: int)` → `int`；[绑定实现 L215](../../../../src/modules/model3d/Model3D.cpp#L215)。
- `getMaterialBaseColorA(matIndex: int)` → `float`；[绑定实现 L273](../../../../src/modules/model3d/Model3D.cpp#L273)。
- `getMaterialBaseColorB(matIndex: int)` → `float`；[绑定实现 L272](../../../../src/modules/model3d/Model3D.cpp#L272)。
- `getMaterialBaseColorG(matIndex: int)` → `float`；[绑定实现 L271](../../../../src/modules/model3d/Model3D.cpp#L271)。
- `getMaterialCount()` → `int`；[绑定实现 L213](../../../../src/modules/model3d/Model3D.cpp#L213)。
- `getMeshCount()` → `int`；[绑定实现 L212](../../../../src/modules/model3d/Model3D.cpp#L212)。
- `getMorphTargetCount(meshIndex: int)` → `int`；[绑定实现 L288](../../../../src/modules/model3d/Model3D.cpp#L288)。
- `getMorphTargetName(meshIndex: int, morphIndex: int)` → `string`；[绑定实现 L289](../../../../src/modules/model3d/Model3D.cpp#L289)。
- `getVertexCount(meshIndex: int)` → `int`；[绑定实现 L214](../../../../src/modules/model3d/Model3D.cpp#L214)。
- `hasTexCoords(meshIndex: int)` → `bool`；[绑定实现 L241](../../../../src/modules/model3d/Model3D.cpp#L241)。

## 接收者见绑定源码

- `getName()` → `string`；[绑定实现 L356](../../../../src/modules/model3d/Model3D.cpp#L356)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
