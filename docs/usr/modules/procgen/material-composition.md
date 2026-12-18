# 可组合 PBR 贴图

`procgen/texture/PbrComposition.h` 提供 CPU 材质组合：将现有配方生成的
`PbrTextureSet` 组成有序覆盖 DAG，编译一次后以独立参数覆盖烘焙多个实例。
输出仍是六张对齐的 PBR 贴图，交给已有纹理上传和材质绑定流程。
这是 issue #823 的 CPU 基础切片，不是通用 GPU 节点图编译器。

```cpp
#include "procgen/texture/EverydayMaterials.h"
#include "procgen/texture/PbrComposition.h"
#include <array>

// parameters 已设置共同尺寸及 seed；调用方检查所有 Result。
auto steel = EverydayMaterials::steel(parameters);
auto paint = EverydayMaterials::paint(parameters);
auto dust = EverydayMaterials::cement(parameters);
if (!steel || !paint || !dust) { /* 向调用方返回对应诊断 */ }
else {
    using Node = PbrCompositionNode;
    using Source = PbrCompositionSource;
    using Blend = PbrCompositionBlend;
    std::array nodes{
        Node{{1}, Source{*steel.value()}},
        Node{{2}, Source{*paint.value()}},
        Node{{3}, Source{*dust.value()}},
        Node{{4}, Blend{{1}, {2}, std::cref(paintMask), .8f}},
        Node{{5}, Blend{{4}, {3}, std::cref(dustMask), .2f}}
    };
    auto plan = PbrComposition::compile(nodes, {5}, width, height);
    if (plan) {
        std::array instance{PbrCompositionOverride{{4}, .3f}};
        auto baked = plan.value()->bake(instance);
        // 检查 baked；六张图由返回的 PbrTextureSet 独立拥有。
    }
}
```

节点 ID 在定义内唯一且非零；与容器下标无关，允许前向引用、共享子表达式。
重排数组不改变求值顺序；交换 blend 的 base/top 会改变结果。每次 bake 的覆盖只
作用于该次调用，使用稳定 blend ID。重复、未知、不可达或 source ID 的覆盖均失败。
目前没有全局资产身份、持久化格式或缓存键；不把本地节点 ID 当作跨资产 handle。

RGB 源默认 sRGB，编译时解码，线性空间组合，输出编码回 sRGB。
已在线性空间的源显式指定 `PbrAlbedoEncoding::Linear`。alpha 是覆盖，不做 sRGB
转换，也不隐式选择透明渲染队列。遮罩仅使用红通道，缺失遮罩为 1。
`w = clamp(mask.red * opacity, 0, 1)`，opacity 必须有限且在 [0,1]。
法线先解码/归一化，再按覆盖权重插值/归一化；相反方向抵消时保留下层方向。
这不是 RNM 细节叠加，也不混合编码后的法线 RGB。

缺失通道采用白色 RGBA、+Z 法线、roughness .5、metallic 0、height .5、AO 1。
粗糙度、金属度、高度与 AO 分别线性混合，不由颜色反推。
所有源和遮罩必须是相同尺寸的 RGBA8；首版不做重采样、UV 变换或随机平铺。
透射非零或 IOR 非 1.5 的源明确返回 Unsupported；不近似玻璃光学混合。

预算：64 个节点、最多 1,048,576 个输出像素、总计最多 192 MiB 源/遮罩
快照像素数据。每个源像素占 44 字节，每个遮罩像素占 4 字节；在分配快照前检查预算。
编译验证所有节点（含不可达节点），只保留输出闭包。每像素通过拓扑顺序只求值
每个共享节点一次，中间保持浮点，输出时才量化。不创建 shader 变体或全局缓存。
编译/烘焙是离线或 worker 工作，不应放在逐帧 draw 循环。

编译仅在调用期间借用定义/图像，产生拥有像素的不可变快照。调用方在编译期间
不得修改输入；之后可销毁全部源。独立 const bake 可并发，不修改 plan，也不调用
脚本、回调或图形 backend。资源上传仍须在原有图形线程上进行。编译失败不影响旧
plan；替换运行时材质应继续使用候选验证后发布的现有机制。

边界契约：提供 C++ CPU compile/bake；不新增 capability、ECS/Link、事件、脚本
binding 或工具协议，不改变原有材质字段权威所有权。不引入新的模块或依赖。
原生 GPU 分层、HDR 发光组合、动态坐标、持久化/热重载及编辑器图接入仍未实现，
因此不能将本切片视为 issue #823 的全部 A1–A5 完成，也不能据此声称任何后端的
新增实时组合能力或裁剪等级。

契约测试位于 `test/unit/procgen/procgen_everyday_materials.cpp`，涵盖 sRGB 数值、
遮罩端点、法线边界、DAG 复用/存储重排、输入销毁与实例隔离、非法数据和真实
steel/paint/terracotta 配方组合。

## 现有脚本入口中的组合预设

注册表新增显式选择的 `pbr.composite.coated_metal`，由 steel、paint、cement 三个
现有源配方经两个独立种子流的周期噪声遮罩组合而成。不会替换任何默认材质。
`paintCoverage`（默认 .8）和 `dustCoverage`（默认 .2）范围为 [0,1]，控制噪声
阈值而非承诺精确面积百分比；0 完全关闭，1 完全覆盖。预设尺寸各轴为 1–1024。

```squirrel
local created = procgen.newParams();
if (!created.ok) throw created.status.summary;
local params = created.value;
params.setSize(256, 256);
params.setSeed(42);
params.setFloat("paintCoverage", 0.8);
params.setFloat("dustCoverage", 0.2);
local result = procgen.generatePbrMaterial("pbr.composite.coated_metal", params);
if (!result.ok) throw result.status.summary;
local maps = result.value;
// getAlbedo/getNormal/getRoughness/getMetallic/getHeight/getAo 与原配方相同。
```

该预设使用相同组合核心，覆盖六个物理通道，不要求新增脚本对象或复制句柄所有权
机制。C++ 契约测试覆盖注册、metadata、确定性、seed 变化、关闭/全覆盖端点和错误输入。
脚本入口仍复用已有 binding；本切片未宣称新的 VM/渲染端到端验收。
