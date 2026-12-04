# HUD Gallery

运行 `make run/linux-debug GAME=examples/hud-gallery`，或在本目录执行 `eve run`。

[hud.nut](hud.nut) 中的 `HudPanel` 继承 `eve.UIComponent`，统一配置 Host 的锚点、
安全边距、缩放和输入策略。各面板在 `build()` 中声明控件，主脚本通过 `mountAs(name)`
挂载，通过 `setProps()` 提交生命、冷却、通知与画布配置。组件在渲染前按稳定 ID
协调控件树。技能槽使用
`bindClick` 把点击交给玩法回调，卸载面板时自动注销。

新增面板时，可参照 `Quest` 继承 `HudPanel`、声明位置和尺寸，再用唯一的 Host 名称挂载。
只展示信息的面板设为 `interactive = false`，交互面板按内容尺寸占用输入区域。
画布使用 1280×720 设计尺寸，安全边距按显示逻辑像素计算。F1/F2 提交新的画布配置。

- 点击场景或装饰 HUD：扣除 15 点生命，展示即时值与延迟拖尾。
- Q / 点击 PULSE：启动四秒冷却，径向遮罩显示剩余比例。
- 点击 E 对应的按钮：验证第二个技能槽独立路由。
- R：恢复生命。
- F1：切换 HUD 用户缩放 1 / 1.25。
- F2：切换安全边距 24 / 90 个显示逻辑像素。
- V：切换 1280×720、1280×800、1680×720。
- 切换窗口尺寸时检查四角与底部锚点；技能按钮支持已有焦点导航。

`ui.resourceBar` 子节点为 `/background`、`/trail`、`/value` 和 `/label`；
`ui.skillSlot` 子节点为 `/activate`、`/cooldown` 和 `/key`。
生命和冷却由主脚本的 `hudState` 管理。生命变化时，资源条通过 `animateItemValue` 启动拖尾，延迟 350ms 后用 450ms 缓降。重复受伤从当前显示值重新过渡。冷却进度由技能栏的 `build()` 读取。

首版径向填充是纯色扇形/圆环，不采样贴图；线性填充支持贴图及 UV 裁剪。
Host 级输入穿透用于纯展示面板，混合界面应将交互区域分到独立 Host。
世界坐标标记继续使用现有 `setHostWorldAnchor`，本示例不构造 3D 场景。

`Window.setSize` 当前会重建窗口与 UI 后端，因此示例在切换尺寸后重新注册纹理并重挂载 HUD。
游戏状态保持不变；纹理注册 ID 只在所属后端的生命周期内有效。

## 2026-11-13 画面复查

将 HUD 参考画布调整为 1280×720，放大资源与目标文本；增加脉冲/冲刺图标和训练中继站，保留血量尾条、冷却、输入穿透及分辨率切换。

[前后截图与运行验证](../../docs/images/examples/review-2026-11-13/nine-improved/README.md)。
