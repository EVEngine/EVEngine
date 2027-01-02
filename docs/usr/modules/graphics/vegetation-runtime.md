# 场景植被风动与人物拨开

每个场景创建一个 `VegetationRuntime`，统一驱动树枝、草、灌木的风动与人物交互。
完整可运行示例：`examples/vegetation-interaction`，WASD 移动，Space 切换自动行走，
F 切换风，I 切换人物交互。演示使用合成的带权重网格。

```squirrel
function requireVegetation(result) {
    if (!result.ok) throw result.status.summary;
    return "value" in result ? result.value : null;
}
local vegetation = requireVegetation(gfx.newVegetationRuntime());
// 中心、半范围、网格分辨率；Y 是人物胶囊影响植物根部的采样平面。
requireVegetation(vegetation.configure(0.0,0.5,0.0,8.0,2.0,8.0,64,64));
requireVegetation(vegetation.setWind(1.0,0.3,0.75));
local source = eve.VegetationInteractor();
source.radius = 1.0;
source.height = 2.2;
source.setPosition(0.0,0.0,0.0); // 胶囊底部
local handle = requireVegetation(vegetation.registerInteractor(source));
```

每帧先完成角色运动，再更新 `source.setPosition` 和 `source.setVelocity`，调用
`vegetation.updateInteractor(handle,source)`、`vegetation.advance(dt)`，最后在绘制前对
参与植被渲染的材质调用 `vegetation.prepareFrame(gfx,material)`。这些操作返回的 Result
都必须检查；dt 超过一秒时分步推进，不能丢弃模拟时间。

PBR 植被网格需要根部/枝条/叶片权重和 pivot。导入模型复用已有
`Model3D.prepareFoliageDeformation`；自行创建网格可用
`gfx.setVegetationMeshFactors(mesh,factors)` 上传每顶点九个浮点数：pivot XYZ、弯曲、枝条、
叶片、差异系数、边界高度、边界半径。根部权重为零。不要再对同一网格叠加 CPU 形变或另一个风动着色器。

接入天气时，在场景组合代码中调用
`vegetation.setWeatherWind(weather.getWindSpeed(),weather.getWindDirection())`；方向遵循天气模块，
12 m/s 映射为植被强度 1。`setWind` 显式切回手动风，`isWeatherWind()` 可查询模式。
不使用天气时无需创建 Weather。`getTime()` 返回供脚本显示/控制使用的浮点秒数。

人物离开后植物阻尼回弹；静止人物持续撑开周围植被。撤销人物时调用
`vegetation.withdrawInteractor(handle)`，句柄立即失效，旧位置的恢复继续。场景重载重新注册
人物，退出场景时在 Graphics 销毁前检查 `vegetation.release()`。

交互是固定 X/Z 范围内的地面采样层，支持 9 个影响层与最多 64 个角色源。不同楼层使用不同
运行时。草木拨开属于视觉效果；树干阻挡人物仍由原有物理碰撞处理。

C++ 的导入管理器适配、所有权、成本和后端契约见
[实现说明](../../../dev/vegetation-runtime.md)。当前 GPU 路径为 Vulkan 与原生 WebGPU；
浏览器未提供数组更新能力时返回明确的 Unsupported。
