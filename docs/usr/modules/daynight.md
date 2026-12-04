# 昼夜循环模块

**脚本入口：** `eve.DayNight()`

一个随时间流逝驱动太阳、天空与光照的昼夜循环系统。模块维护一个 24 小时
时钟（速度可调），每帧按当前**太阳高度角 / 方位角**重新摆放方向光，并按需
生成一张程序化天空盒立方体贴图（天空渐变 + 太阳光盘 + 夜间星空）作为 3D
IBL 环境光，使**天空盒角度与反射天空都跟随太阳转动**。

入夜后（太阳低于地平线）可切换互补的光照系统，每个都以一组 `Light3D`
实体实现：

- **月光（moonlight）**：来自月亮方向的冷色方向光；
- **星光（starlight）**：微弱偏蓝的环境光，柔和地托起夜色；
- **火焰（fire）**：位于调用者指定篝火位置的暖色点光源；
- **萤火虫（fireflies）**：一组暖色、缓慢漂移的点光源。

演示场景见 `examples/daynight`（`eve run examples/daynight`）。

独立天空路径见 `examples/uds-sky`。`daynight.prepareSky(gfx, profileJson)`
返回拥有独立时钟和 GPU 大气资源的 `Result<SkyRuntime>`，不初始化或更新上面的旧系统。
配置格式为 `eve.sky-profile`、版本 4（版本 1 按关闭高度雾迁移，版本 1/2 不启用薄云资源）、模式 `atmosphere`；版本 3 的 `wispsAsset` 指向 VFS 中的薄云资源清单。准备会读取资源、烘焙查找表并创建
GPU 资源，应在初始化阶段调用。检查结果的 `ok` 后，通过 `value.attach()` 挂接，
每帧调用 `value.advanceSeconds(dt)`（浮点秒数）；`value.frame()` 返回状态结果，
`value.detach()` 移除渲染贡献。以上方法返回的 Result 都需要检查。
版本 4 增加 `cloudMotion`：`phase`、`speed`、`timeScale`、`windMultiplier`。
云时间按注入的累计秒数乘后三个值，再叠加初相位和资源初始时间；归一化的形变相位与太阳光照原子发布。
版本 1–3 的云速显式迁移为零。`frame()` 的值包含 `cloudTime` 与 `wispsMorphPhase`，渲染和反射采集不会推进它们。
`sky-animated.json` 使用插件独立天空的默认云速 0.35；在示例顶部选择该文件即可启用形变动画。
对象由脚本拥有，垃圾回收时移除贡献并释放网格和着色器；固定尺寸 Canvas 遵循 Graphics 的既有所有权。
当前实现大气、背景高度雾与导入薄云的时间形变，完整云雾、天气及
UDS 像素一致性仍在开发中；不要把此示例视为完整 UDS 替代品。

## 异世界天空

`eve.sky-profile` 版本 7 为 `daynight.prepareSky()` 增加独立的 `celestial` 配置。
运行 `eve run examples/uds-sky` 可查看红日、双月、带环行星与自定义星图。

- `sunDisk` 的 `color` 使用线性 HDR RGB，`radiusDegrees` 为角半径。
  太阳盘沿现有主星轨道运动，主星的散射照明仍由 `sun.irradiance` 控制。
- `starfield` 的 `density` 控制程序化星点密度（0–1），`color` 控制星空色调与强度，
  `rotationDegrees` 绕世界 Y 轴旋转星空，`twilightElevationDegrees` 指定星空由全亮到隐藏的太阳高度角。
  可把 `map` 设为 `null`，或者填写
  `{path, width, height}` 叠加自定义星图。路径使用 VFS，图像为无文件头的 sRGB
  RGBA8 等距柱状纹理，从北极到南极逐行存放，每边最多 4096 像素。样例提供了可替换的星图。
- `bodies` 最多四项，按远到近排列。每项用 `radiusDegrees` 指定角半径，
  用 `inclinationDegrees`、`yawDegrees`、`phaseDegrees` 与 `periodHours`
  定义轨道，周期单位是模拟小时。初始相位为 0 时天体位于该轨道的地平线。
  `surface` 可选带陨石坑的 `rocky` 或带条纹云带的 `gasGiant`。天体根据主星方向呈现明暗面，
  `ambient` 控制背光面的最低亮度。
  `ringOuterRadius` 为 0 时关闭环带，否则使用天体半径的倍数，
  再通过 `ringTiltDegrees` 调整环带倾斜。

主视图和反射共用相同的时钟与天体状态。天体受大气透射、地平线和云层遮挡影响。
当前天体采用固定角尺寸的程序化球面和环带，适合天空背景。
版本 7 可将 `wispsAsset` 和 `proceduralSeed` 同时设为 `null` 以使用无薄云的天空。

## 基本用法

```squirrel
local daynight = eve.DayNight();
daynight.init(gfx);
daynight.setTimeOfDay(12.0);        // 正午
daynight.setSpeed(0.5);             // 每个真实秒前进 0.5 个模拟小时
daynight.setFirePosition(0.0, 0.6, 0.0);
daynight.addFirefly(2.0, 0.8, 1.0);
daynight.setNightLight("fireflies", true);

// 每帧、在 gfx.render3D() 之前：
daynight.update(dt, gfx);
camera.setAmbient(daynight.getAmbientR(),
                  daynight.getAmbientG(),
                  daynight.getAmbientB());

// 用同一套太阳方向和大气衰减颜色驱动体积云，日落霞光会与天空一致。
cloud.setLightDirection(daynight.getSunDirX(), daynight.getSunDirY(), daynight.getSunDirZ());
cloud.setCloudLightColor(daynight.getSunR(), daynight.getSunG(), daynight.getSunB());
gfx.render3D();
```

`daynight.update` 会同步更新方向光、背景色与程序化天空盒；相机环境光需通过
`getAmbientR/G/B()`（或 `getAmbientBrightness()`）由脚本喂给相机。

## 时钟与太阳

| API | 说明 |
|-----|------|
| `setTimeOfDay(h)` / `getTimeOfDay()` | 设置 / 读取钟表时间（`[0,24)` 小时） |
| `setSpeed(hprs)` / `getSpeed()` | 每个真实秒前进的模拟小时数 |
| `setPaused(b)` / `isPaused()` | 暂停 / 恢复时间流逝 |
| `isNight()` | 太阳是否低于地平线（入夜） |
| `getSunElevation()` / `getSunAzimuth()` | 太阳高度角 / 方位角（度） |
| `getSunDirX/Y/Z()` | 指向太阳的世界方向（单位向量） |
| `getSunIntensity()` | 太阳能量 `[0,1]`，低于地平线为 0 |
| `setTurbidity(v)` / `getTurbidity()` | 大气浑浊度 `[1.5,10]`；越高，地平线雾霾与暖色霞光越强 |
| `setMieStrength(v)` / `getMieStrength()` | 米氏气溶胶强度 `[0,4]`，控制太阳周围光晕与地平线泛白 |
| `setSkyExposure(v)` / `getSkyExposure()` | 天空写入 RGBA8 cubemap 前的曝光 `[0.05,8]` |
| `applyAtmosphere(volumetric)` | 将当前太阳方向、直射光、天空色和天气影响统一写入 `Volumetric` fog/cloud 对象，避免脚本分别维护不一致参数 |

太阳高度角在正午达到约 `70°`，方位角在一天内转动 360°。

## 天空与环境

| API | 说明 |
|-----|------|
| `setSkyboxEnabled(b)` / `isSkyboxEnabled()` | 开关程序化天空盒（IBL 环境光） |
| `setWeatherInfluence(cloudiness, flash)` | 注入天气影响：云量 `[0,1]` 压低天空、日光与星光，闪电亮度 `[0,1]` 短暂照亮环境 |
| `getWeatherCloudiness()` / `getWeatherFlash()` | 读取当前云量和闪电环境光影响 |
| `getSkyR/G/B()` | 地平线处天空基调色（用于清屏背景） |
| `getAmbientR/G/B()` / `getAmbientBrightness()` | 建议的相机环境光 |

天空使用波长相关的瑞利散射、近似米氏散射、太阳路径消光和多散射底色生成，
因此低太阳高度会自然产生暖色太阳、地平线霞光和更宽的气溶胶光晕。天空盒为
每面 128×128；仅在太阳角变化到新“桶”或大气参数改变时重新生成，避免逐帧
GPU 分配。当前图形后端的环境贴图格式仍为 RGBA8，模块使用 ACES 拟合曲线映射
物理辐亮度；后端升级至浮点环境贴图后可移除此中间映射。

## 夜间光照系统

| API | 说明 |
|-----|------|
| `setNightLight(name, b)` / `isNightLight(name)` | 开关命名光照系统 |
| `setFirePosition(x,y,z)` | 设置篝火点光源位置 |
| `addFirefly(x,y,z)` | 添加一只萤火虫锚点（上限 8 只） |
| `clearFireflies()` / `getFireflyCount()` | 清空 / 读取萤火虫数量 |

命名系统：`"moonlight"` / `"starlight"` / `"fire"` / `"fireflies"`。除星光通过
环境光实现外，其余均为逐帧启停与摆位的 `Light3D` 实体。

## 实现方式

- **太阳轨道**：由时钟推导高度角 / 方位角，再换算为世界方向驱动方向光，
  高度角低时太阳能量平滑衰减至 0。
- **程序化天空盒**：每张面计算波长相关的大气单次散射、太阳消光及近似多次
  散射，叠加具有真实角尺度的太阳盘，夜间再撒上确定性星光；同一天空写入 IBL，
  使可见天空与材质反射保持一致。
- **夜间光源**：月亮为方向光，篝火为暖色点光，萤火虫为绕锚点正弦漂移的一
  组点光；全部按命名开关启停。

### PR #287 新增绑定

- 反射链、HDR 与探针相关 API：`applyReflectionProbeSky`

天空配置版本 5 要求 `heightFog.directionalElevationRange`：两个有限、递增或相等的
太阳方向 Y 值，范围 [-1,1]。递增时将雾的定向颜色从零线性增至配置值；
相等则禁用衰减。版本 1—4 迁移为禁用，不改变原有输出。该参数不控制物理大气透射项。

## 补充绑定参考

参数与接收者见 [源码生成参考](daynight/api-reference.md)，使用前先确认本章的前置条件与生命周期。
