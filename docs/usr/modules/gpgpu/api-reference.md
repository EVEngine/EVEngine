# gpgpu：补充绑定参考

本页由当前源码的绑定目录生成，补充主章尚未逐项解释的入口。先读主章的任务流程、
初始化条件和生命周期，再查本页；本页不代表每个设备或平台都已执行这些 API。
`dynamic` 表示静态提取器无法表达具体脚本投影，Result/异常/借用语义以绑定实现为准。
参数列没有默认值：不要从 C++ 默认实参推断脚本实参可省略。

## EcsShaderSystem

- `clearBuffers()` → `void`；[绑定实现 L472](../../../../src/modules/gpgpu/Gpgpu.cpp#L472)。
- `getGpgpu()` → `Gpgpu`；[绑定实现 L455](../../../../src/modules/gpgpu/Gpgpu.cpp#L455)。
- `getLocalSize()` → `int`；[绑定实现 L460](../../../../src/modules/gpgpu/Gpgpu.cpp#L460)。
- `getShader()` → `ComputeShader`；[绑定实现 L458](../../../../src/modules/gpgpu/Gpgpu.cpp#L458)。
- `setLocalSize(localSize: int)` → `void`；[绑定实现 L459](../../../../src/modules/gpgpu/Gpgpu.cpp#L459)。

## GpuBuffer

- `writeData(data: ByteData, dstOffset: int)` → `void`；[绑定实现 L426](../../../../src/modules/gpgpu/Gpgpu.cpp#L426)。
- `writeFloat32(floatIndex: int, value: float)` → `void`；[绑定实现 L428](../../../../src/modules/gpgpu/Gpgpu.cpp#L428)。

## GpuSequence

- `getStatus()` → `string`；[绑定实现 L447](../../../../src/modules/gpgpu/Gpgpu.cpp#L447)。

## 接收者见绑定源码

- `packEcsFloats(entities: dynamic, slot: string, fields: dynamic, buf: GpuBuffer)` → `int`；[绑定实现 L474](../../../../src/modules/gpgpu/Gpgpu.cpp#L474)。
- `packEcsFloatsRange(entities: dynamic, slot: string, fields: dynamic, buf: GpuBuffer, firstEntity: int, entityCount: int)` → `int`；[绑定实现 L475](../../../../src/modules/gpgpu/Gpgpu.cpp#L475)。
- `unpackEcsFloats(entities: dynamic, slot: string, fields: dynamic, buf: GpuBuffer, entityCount: int)` → `int`；[绑定实现 L476](../../../../src/modules/gpgpu/Gpgpu.cpp#L476)。
- `unpackEcsFloatsRange(entities: dynamic, slot: string, fields: dynamic, buf: GpuBuffer, firstEntity: int, entityCount: int)` → `int`；[绑定实现 L477](../../../../src/modules/gpgpu/Gpgpu.cpp#L477)。


重建：`python3 scripts/generate_binding_contracts.py --json-output eve-api.json`，
再运行 `python3 scripts/generate_user_api_reference.py --catalogue eve-api.json`。
