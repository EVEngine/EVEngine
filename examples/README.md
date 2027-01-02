# EVEngine 示例总览

- [pcm-2a03](pcm-2a03/README.md)：通用 PCM 流式播放，脚本合成 2A03 风格跳跃、金币和受伤音效，实时波形与缓冲计数。

- [stylized-meadow](stylized-meadow/README.md)：三阶卡通草坪，可调蓝噪声覆盖、GPU 实例化、两组四帧摇曳、同帧阴影取色与稀疏蓝噪声变色。

- [modern-battlefield](modern-battlefield/README.md)：现代陆空动态战场，24 类独立细化资源与逐件检视截图、可转炮塔/炮管、射击弹道、直升机旋翼与飞行编队。

- [agent-starter-2d](agent-starter-2d/README.md)：键盘移动、灯标交互、字体 HUD 和只读 Play 观察。
- [agent-starter-3d](agent-starter-3d/README.md)：第三人称跟随、材质与同一灯标交互。

- [agent-lookdev](agent-lookdev/README.md)：固定相机与光照下的灰球、金属、木色表面和角色替身。

[English](README.en.md)


所有示例的统一运行方式（`<platform>` = `win32` / `linux` / `macosx`）：

```bash
make run/<platform>-debug GAME=examples/<name>
```

部分示例另有 Makefile 快捷入口：`make devlab` / `basic` / `ecs` / `rpg` / `inventory` / `building`。
新手建议顺序：`devlab` → `basic` → 你感兴趣的玩法示例 → 程序化生成示例。

## 示例规范（新增示例必读）

`python3 scripts/check_examples.py` 在 CI 的 `source-quality` 阶段强制目录契约，
`scripts/smoke_examples.sh` 在 Linux 阶段强制运行时契约：

1. **目录形式**：`examples/<name>/` 要么是可运行示例（`main.nut` + `config.nut`），要么是在
   `scripts/check_examples.py` 的 `NON_RUNNABLE_EXAMPLES` 中登记了原因的非运行样例
   （C++ 程序 / 插件 / 资产包）。新增目录两者都不满足时 CI 直接失败。
2. **`config.nut` 必须赋值 `config` 表**：引擎先给默认 `config`，再 `dofile("config.nut")`。
   自造的 `window_title` / `window_width` 之类全局不会被读取，窗口会静默退回默认 800×600。
3. **每个示例目录都要有 `README.md`**：说明演示内容、运行命令、操作方式与相关文件。
4. **新增示例无需编辑本文件**：示例由目录自动发现；本页列表在文档维护时集中整理，已有链接仍须有效。
5. **至少运行 2 秒不报错**：`scripts/smoke_examples.sh` 逐个启动可运行示例，`MIN_RUN_SECONDS`
   （默认 2 秒，CI 同为 2 秒；每个示例实际观察 `RUN_SECONDS`，默认 6 秒）之后进程必须
   仍然存活，且日志中不得出现 `frame error`、
   `Run failed:`、`eve_init failed`、`failed to load:` 等错误标记；提前退出或非零退出码都算失败。
   新示例因此必须真的能启动并进入帧循环，不能靠“跳过”过 CI。

本地自查：

```bash
python3 scripts/check_examples.py                      # 目录 / 文档 / 登记契约
python3 scripts/check_examples.py --print-missing-rows # 打印缺失的登记行
MIN_RUN_SECONDS=2 RUN_SECONDS=6 bash scripts/smoke_examples.sh <name>
```

Windows 本地直接跑同样的命令即可：脚本自身按 UTF-8 写 stdout/stderr，`--print-missing-rows`
打印的中文标题不会因为控制台代码页是 GBK 而报错（约定见 `AGENTS.md` 与
`scripts/tests/test_utf8_stdio.py`）。

## 开发者体验

| 示例 | 演示能力 |
|---|---|
| [building_village](building_village/README.md) | 3D/平面房屋工坊、蓝图、村镇复制、独立改造与存档 |
| [terrain-navigation-lab](terrain-navigation-lab/README.md) | Real Cesium Man, configurable slope costs, A*/flow-field and capsule terrain traversal; full-map and character cameras. |
| [advanced-ballistics](advanced-ballistics/README.md) | 12 格高级弹道实验室：预瞄追踪、环绕、随机游走、变速、反弹和组合触发 |
| [world-sweep-ballistics](world-sweep-ballistics/README.md) | World3D sphere sweeps, optional collision, ricochet, trigger-only contacts and custom-function piercing |
| [ground-fissure](ground-fissure/README.md) | 参数化地裂：Voronoi 地块、分支传播、碎石扬尘、三种预设、调参与重播 |
| [meteor-impact](meteor-impact/README.md) | 陨石雨范围攻击、随机落点、错峰爆炸与弹道碎块 |
| [surface-vine-growth](surface-vine-growth/README.md) | 贴面爬藤：7–10 tip 沿房屋/地面/山脉表面爬行并分叉生长 |
| [explosion-lab](explosion-lab/README.md) | 3D 爆炸物理、火球、上升烟雾、火星与冲击环 |
| [ember-guard](ember-guard/README.md) | 焰卫：六枚环绕火球自主索敌、命中爆燃、返回护卫的俯视角特效场景 |
| [game-tutorial](game-tutorial/README.md) | EveScript import、输入与碰撞、程序纹理、HUD、热重载及严格版本化存档 |
| [physics-bake-replay](physics-bake-replay/README.md) | 刚体、布料、绳索、粒子真实录制与持久化，源停用后双实例独立重放 |
| [railgun-3d](railgun-3d/README.md) | 超电磁炮 3D：瞬闪光束、黄红冷却弹道、等距烟圈与白蓝飘散粒子 |
| [physics-workshop](physics-workshop/README.md) | 3D 悬索、气动布帆、双配重滑轮与共享阵风场综合模拟 |
| [conveyor-belt](conveyor-belt/README.md) | 3D 传送带：材质 UV 滚动 + Shape3D 切向速度同速驱动货物 |
| [physics-force-lab](physics-force-lab/README.md) | 2D/3D 场效果、排水浮力、机翼升阻力与轮胎转动 |
| [devlab](devlab/README.md) | 运行时即编辑器：`--debug` 下的控制台 / REPL、快照、暂停、热重载、错误切片、AI 面板（**旗舰示例，先跑这个**） |
| [ai-game](ai-game/README.md) | AI 驾驶真实游戏：Agent 通过 MCP 读状态 / 改数值 / 截图 / 快照复位（含一键复现脚本 `agent_demo.py`） |
| [ai-editor](ai-editor/README.md) | AI 现场生成项目专属编辑器：`eve mcp` 无头主机 + JSON View + ViewModel 双向绑定（含 `editor_demo.py`） |
| [inspector-demo](inspector-demo/README.md) | DevTools 属性检视器：自动扫描脚本类及其属性并渲染为可编辑面板（MVVM） |
| [hud-gallery](hud-gallery/README.md) | 游戏 HUD：设计画布、安全边距、纹理血条、受伤拖尾、技能冷却与输入穿透 |
| [editor-ui-gallery](editor-ui-gallery/README.md) | 可复用编辑器 UI 套件展示：图标字体、菜单栏、工具栏、搜索侧栏、分屏、卡片、表单控件与游戏内 HUD 共存 |
| [editor-workspace-shell](editor-workspace-shell/README.md) | 固定 IDE 布局壳：AppFrame / DockArea / PanelFrame / TabContainer + WorkspaceLayoutShell，替代可任意拖动的多 Panel |
| [editor-host-world](editor-host-world/README.md) | EditorHost 金样例：Action+Voxel Package autoMount + Mode A MCP attach（&lt;30 行胶水） |

## 入门与基础

- [growth](growth/README.md)：作物阶段/浇水/收获与畜牧喂养/产奶/繁殖的确定性生长模拟（独立实体，不绑 hex）。
- [ironwarden-retarget](ironwarden-retarget/README.md)：RX-78-2 风格 SCAD 机甲、人体骨架导入、23 骨骼重定向、8 个动作与完整 HDR 渲染。

| 示例 | 演示能力 |
|---|---|
| [basic](basic/README.md) | 六步 2D 入门：矩形 → 图片 → 移动 → 物理 → 粒子 → 火焰；另含两个 UI 变体 |
| [ecs](ecs/README.md) | 脚本 ECS（Component / Entity / System）；`gpu_main.nut` 为 compute shader 变体 |
| [scene-ecs](scene-ecs/README.md) | 场景树与脚本 ECS 打通：SceneEntity 行为、eve.view 批量查询 |
| [primitive-drawing](primitive-drawing/README.md) | 长期 `Primitive3D` 脚本 API：2D / 3D 基础图形绘制 |
| [touch-gestures](touch-gestures/README.md) | 触摸标准手势、自定义组合、屏幕摇杆与按钮 |
| [video-playback](video-playback/README.md) | MP4/H.264 + AAC 音画同步、暂停、循环与静音 |

## 2D 玩法系统

| 示例 | 演示能力 |
|---|---|
| [environment-query](environment-query/README.md) | 环境查询：圆环位置候选、评分诊断、消费者显式选点与移动。 |
| [enemy-vision](enemy-vision/README.md) | 每敌人锥形视野：`SensingWorld` QueryCone + `NpcAi` `remember(vision)` 与追击状态 |
| [rpg](rpg/README.md) | RPG 五系统：属性 / 效果 / 状态 / 技能 / 结算（最小可玩动作 RPG） |
| [rpg-classic](rpg-classic/README.md) | 经典回合制 RPG 纵向切片：`eve.RPG()` + `eve.Inventory()` + `map` 的数据驱动界面 |
| [inventory](inventory/README.md) | 背包：物品定义、主背包 / 任务栏 / 仓库、装备穿脱、跨包转移 |
| [cardgame](cardgame/README.md) | 可玩的双人德州扑克：四轮下注、AI、七选五牌型、真实烧牌与 52 张 CC0 牌面 |
| [dialogue](dialogue/README.md) | 对话 + Avatar：Squirrel generator 剧情、i18n 翻译表、分层立绘、程序化台词池（.dnut） |
| [galgame](galgame/README.md) | 完整视觉小说《潮汐电台》：原创美术、分支结局、AUTO/SKIP/回想与存读档 |
| [building](building/README.md) | 建筑放置：地形约束、道路邻接、鬼影预览、旋转拆除 |
| [building-tilemap](building-tilemap/README.md) | 在等距 / 六角 tilemap 上放置建筑（2D 精灵穿插） |
| [autotile-production](autotile-production/README.md) | 生产级 autotile：岸线 / 墙体 / 瀑布三层规则与动画帧（零美术资源） |
| [swappable-tilesets](swappable-tilesets/README.md) | RPG Maker 风格图集接入：可替换 tileset + 自动拼接 |
| [pixelworld](pixelworld/README.md) | Noita 风格的分块沙、水、油、火焰与蒸汽像素物质仿真 |
| [iso-grid-walk](iso-grid-walk/README.md) | 独立 2.5D PNG 经可插拔 pipeline 生成 TileSet，方格移动与 A* |
| [hd2d-riverside](hd2d-riverside/README.md) | HD2D 河畔验收：真实像素素材、正交地图与 16 种地面图块 |
| [dynamic-water-grid](dynamic-water-grid/README.md) | 双网格岸线、逐格守恒水量、等距连续水面 Shader 与素材替换契约 |
| [interactive-shallow-water](interactive-shallow-water/README.md) | GPU 浅水方程交互水面：Saint-Venant 求解 + 角色腿部 Capsule 排水/涌浪 |
| [metroidvania](metroidvania/README.md) | 物理驱动的横版动作游戏：连击、蹬墙跳、空中冲刺、Boss；脚本 ECS 实体 + System |
| [commandery-rts](commandery-rts/README.md) | 将领行政 RTS：框选/编队移动、占领经济点、生产、军饷与叛乱；单位/炮弹为脚本 ECS |
| [sangokushi10](sangokushi10/README.md) | 三国志 10 风格回合竖切：Schema 自定义国家/城池/武将/军团，Social 任命与邻接，Database 排行 |
| [rts-sandbox](rts-sandbox/README.md) | RTS 端到端 Squirrel 组合剖面：命令、生产、编队与结算 |
| [rts-cardfront](rts-cardfront/README.md) | 可玩联动任务：真实采集、工人建造、单位生产与原子卡牌技能 |
| [hex-levels](hex-levels/README.md) | 六边形引擎功能测试关卡：寻路 / FOV / 光照 / 掉落 / WFC（31 关） |
| [map-fog](map-fog/README.md) | 大地图迷雾：`MapFog` 双层云 + mask（解锁 / 选中 / 溶解） |
| [i18n](i18n/README.md) | 本地化：翻译表、占位符、复数规则、热重载 |
| [sprite-animation-vfx](sprite-animation-vfx/README.md) | 2D 精灵动画与 VFX API 的端到端脚本验证 |
| [vehicle](vehicle/README.md) | 通用载具系统：`eve.Vehicle()` + `eve.Weapon()` 的 2D 顶视完整链路 |
| [neon-racing](neon-racing/README.md) | NEON R 参数化跑车、程序化环形公路、vehicle 轮式控制与碰撞、跟车镜头、检查点和圈速 |
| [flight-vehicle-controllers](flight-vehicle-controllers/README.md) | 可复用 `FlyingController`（天空）与 `VehicleController`（汽车），Tab 切换演示 |
| [crowd](crowd/README.md) | 群体行为：2000 个单位在带障碍流场中行军与平滑转向（Boids） |
| [crowd-battle](crowd-battle/README.md) | Native two-army battle: AttackMove formations, narrow passage, real damage and melee admission |
| [gpu-agents](gpu-agents/README.md) | GPU Agents：鱼群 / 生命网格 / 花瓣共享 World、SDF 与固定步长 |
| [composable-rebellion](composable-rebellion/README.md) | 可组合玩法：引擎只存事实、叛乱语义全在脚本（15 个 `eve.*` 模块协作） |

## 3D 玩法与镜头

| 示例 | 演示能力 |
|---|---|
| [camera-controllers](camera-controllers/README.md) | 第三人称相机：follow / orbit / topdown / firstperson / cinematic |
| [fps-arena](fps-arena/README.md) | 第一人称射击 Phase A：镜头 + 胶囊移动 + weapon 事件 → rayCast → combat 伤害 |
| [character-motion-lab](character-motion-lab/README.md) | 三个人物、八种免费动作、跨骨架重定向、同步播放与逐帧观察 |
| [control-rig-editor](control-rig-editor/README.md) | 原生 Control Rig 制作：控制器拖动、FK/Aim/IK 求解图、关键帧、事务撤销与 AnimClip 烘焙 |
| [layered-animation](layered-animation/README.md) | 真实 CC0 KayKit 动作叠加：三段动作单独播放 + `AnimLayerMixer`（走路基底 + 脊柱遮罩攻击覆盖 + 受击叠加） |
| [climbing-motion-matching](climbing-motion-matching/README.md) | 攀爬与动作匹配演示（从示例目录内直接运行） |
| [building-3d](building-3d/README.md) | 3D 地面放置：射线求交、网格吸附、鬼影与放置会话 |
| [climbing-playground](climbing-playground/README.md) | 攀爬与跑酷：真实物理探测、低/高跨越、翻越、空中抓边、阻挡与移动平台 |
| [daynight](daynight/README.md) | 昼夜循环：太阳轨道、程序化天空盒、月光 / 星光 / 火焰 / 萤火虫 |
| [uds-sky](uds-sky/README.md) | 独立天空配置与大气渲染对照场景（完整 UDS 效果开发中） |
| [weather](weather/README.md) | 天气系统：雨 / 雪 / 雷暴 / 雾 / 风，实时滑块 |
| [weapon-lightning](weapon-lightning/README.md) | 可复用参数化雷电：剑刃附魔、移动目标放电、连锁电弧 |
| [weather-daynight](weather-daynight/README.md) | 样条瀑布与河流 / 昼夜天气 / 泡沫水流 / 体积云雾 |
| [vegetation-interaction](vegetation-interaction/README.md) | 场景共享风、人物拨开草木与阻尼回弹，WASD / 自动行走 |
| [snow](snow/README.md) | 可交互积雪：与高度图同尺寸的 `SnowField` 深度场驱动形变与着色 |
| [softbody](softbody/README.md) | 布料与 2D 流体解算器（拖拽 / 排斥 / 吸引） |
| [softbody3d](softbody3d/README.md) | 3D 软体：Verlet 布料 + 体积体与静态 Box3D 碰撞 |
| [layered-cloth](layered-cloth/README.md) | 三层布料联合接触、风力与碰撞开关 |
| [layered-cloth-gpu](layered-cloth-gpu/README.md) | Vulkan Compute 多层布料与驻留顶点直接绘制 |
| [destruction-basic](destruction-basic/README.md) | Chaos 风格破碎 P0：两块焊接盒子 + Strain 场断边 |
| [destruction-clusters](destruction-clusters/README.md) | Chaos 破碎 P3：双岛锚定柱、步进预算、cluster 断边与快照 |
| [lattice-deform](lattice-deform/README.md) | 3D 晶格缩放变形：squash & stretch、局部鼓起、波浪 |
| [sprite-stack](sprite-stack/README.md) | 伪 3D：把 3D 模型切成多层 RGBA 叠片渲染 |
| [armored-command-3d](armored-command-3d/README.md) | 3D RTS 展示：骨骼坦克、编队命令、齐射与指挥所坍塌；Tank/Shell ECS |
| [tactics](tactics/README.md) | 固定镜头 3D 战棋：4 名冒险者对战 6 种骷髅敌人（12×5 方格）；Hero/Foe ECS |
| [venom-transform](venom-transform/README.md) | 毒液变装效果近似：形变与材质过渡 |
| [anime-character-lab](anime-character-lab/README.md) | anime 风格化着色检查：`stylize.newMeshShader(gfx, "anime")` |
| [impasto-paint](impasto-paint/README.md) | 独立厚涂油彩：笔触化 SDF 遮蔽、明暗交界、外扩与侵蚀轮廓 |
| [avatar-document-editor](avatar-document-editor/README.md) | Azure / Avatar 工作区：可编辑分层母稿 + 真实 `eve.Avatar` 图层渲染 |
| [vrm-avatar](vrm-avatar/README.md) | VRM 角色加载与渲染示例 |
| [character-atelier](character-atelier/README.md) | 骨骼捏脸编辑器：现成女性、YSA、脸部关键点、身体比例、姿势、存档与撤销 |
| [character-cape-hair](character-cape-hair/README.md) | 网上下载角色：DynamicBone 飘发/衣服 + Cloth3D 披肩真实物理 |
| [voxel](voxel/README.md) | 流式体素地形 + 方块建造：脚本图集、流式 chunk 与 DDA 拾取 |
| [voxel-terrain](voxel-terrain/README.md) | 体素引擎 + 地形生成：32³ chunk、贪婪矩形合并、视锥/视距裁剪、顶点 AO |
| [ocean-voyage](ocean-voyage/README.md) | 可驾驶 055 展示舰、三频段 FFT 广阔海洋、GPU 驻留绘制、浮力与尾浪泡沫 |
| [smoke-flipbook](smoke-flipbook/README.md) | 引擎气体模拟生成烟雾，烘焙透明 TGA 图集，磁盘重载后用 Flipbook 粒子播放 |
| [fluid3d](fluid3d/README.md) | 体积流体实验室：19 个场景模式（水 / 黏性 / 烟雾 / 颗粒 / 射流 / 网格化 / 多相 / 热耦合 / 泡沫 / 移动 SDF / 重叠查询 / 尾流…）+ 70 余个 opt-in 数值验收脚本 |

## 程序化生成

| 示例 | 演示能力 |
|---|---|
| [procgen](procgen/README.md) | 六种地图算法（BSP / Cellular / Drunkard / Maze / 地形 / WFC）+ 纹理配方 |
| [procedural-textures](procedural-textures/README.md) | 程序化地板纹理：木地板 / 花纹地砖 / 瓷砖，参数排列组合实时预览 |
| [procgen-script-pipeline](procgen-script-pipeline/README.md) | 纯脚本 PointSet 组合、确定性 seed、事务式 hot reload |
| [tileworld-graph-dungeon](tileworld-graph-dungeon/README.md) | TileWorldCreator 风格 GridGraph + PointGraph + MeshGraph 混合地牢、分层构建、增量簇更新与可选物理碰撞 |
| [pcg-biome](pcg-biome/README.md) | UE PCG 风格空间数据、多层运行时 Cell、时间预算与 Scene 实例批次 |
| [pcg-runtime-orchestration](pcg-runtime-orchestration/README.md) | Pcg 运行时编排的数值契约：运行时盖章器 + 生成进度 + 任务队列（无 GPU 场景，等价脚本级单测） |
| [pcg-location-system](pcg-location-system/README.md) | 位置书签：相机位姿 + 玩家位姿 + 控制器 + 场景名的命名书签存取与取景 |
| [pcg-layer-culling](pcg-layer-culling/README.md) | 按渲染层设置相机与阴影剔除距离（layer 8：相机 32 / 阴影 26），远处同层塔必须被剔除 |
| [pcg-scene-player-culling](pcg-scene-player-culling/README.md) | PcgScenePlayer 地形剔除：包围盒 + `terrain` 标签驱动节点可见性，无标签节点保持可见 |
| [pcg-depth-of-field](pcg-depth-of-field/README.md) | Pcg 自动景深对焦：视线命中距离驱动对焦状态机，输出写回相机景深（GBuffer 合成路径） |
| [pcg-detail-overwrite](pcg-detail-overwrite/README.md) | 地形细节覆盖：PointSet 草地点 + 程序化 albedo/normal/mask 烘焙植被，再覆盖细节距离 / 密度 / 每 patch 分辨率 |
| [pcg-snow-wind](pcg-snow-wind/README.md) | 天气雪的世界空间风场：三分量写入与读回校验（非相机跟随偏移） |
| [pcg-thunder-strike](pcg-thunder-strike/README.md) | 雷击事件：确定性 seed 决定落点 / 半径 / 音频片段索引，并逐帧驱动点光源衰减 |
| [pcg-ui-scaler](pcg-ui-scaler/README.md) | UI 父级缩放：按画布高度自适应并夹紧到上限，求值结果直接落地成面板 |
| [pcg-underwater](pcg-underwater/README.md) | 水下效果全链路：深度雾与颜色梯度、时间驱动后期、水焦散 cookie、水下材质、三路音频、粒子与触发体 |
| [pcg-solar-planet](pcg-solar-planet/README.md) | SebLague Episode 02 行星实验：UV/Fibonacci/Cube/Icosphere + fBm/山脊/扭曲/陨石坑高度场 + 三平面着色与海洋壳 |
| [roguelike-generator](roguelike-generator/README.md) | 种子驱动的房间走廊地牢：autotile、装饰、2D ↔ 2.5D |
| [dungeon-generator-3d](dungeon-generator-3d/README.md) | `procgen.generate("level.roguelike", ...)` 的 3D 可配置呈现 |
| [tree-generator](tree-generator/README.md) | 确定性树木：Weber-Penn / 空间殖民两种骨架算法 |
| [bush-generator](bush-generator/README.md) | 低多边形灌木配方（mesh.bush）与参数实时调节 |
| [water-splash-vfx](water-splash-vfx/README.md) | 风格化程序化水花：泥胚片网格 + 半透明噪声浪花材质与迸溅动画 |
| [bush-fog-volumes](bush-fog-volumes/README.md) | 程序化灌木穿过全局与局部体积雾的深度、透明度和多视角检查 |
| [rock-generator](rock-generator/README.md) | 岩石配方：变形 + 程序化石材纹理 + 自动 LOD |
| [castle-generator](castle-generator/README.md) | 城堡配方 `mesh.castle`：同心结构、塔楼与程序化材质 |
| [cave-generator](cave-generator/README.md) | 喀斯特洞穴配方 `mesh.cave`：确定性生成与形态参数 |
| [skyscraper-generator](skyscraper-generator/README.md) | 退台塔楼配方：窗格、尖顶、程序化立面纹理 |
| [urban-generator](urban-generator/README.md) | 城市配方 `mesh.urban` / `urban.parcels`：街区与地块 |
| [housegen](housegen/README.md) | 房屋布局生成 + GLB kit 实例化 |
| [linear-structures](linear-structures/README.md) | 线性可拼接结构：栅栏 / 石墙 / 桥 / 长城 / 树篱 / 拒马 |
| [cable-chain-rope](cable-chain-rope/README.md) | 钢缆 / 铁链 / 麻绳：螺旋多股网格 + 配套 PBR 纹理 |
| [iron-chain-bridge](iron-chain-bridge/README.md) | 铁锁桥：用 `mesh.chain` / `mesh.rope` / `mesh.bridge` 拼出简易吊桥 |
| [hex-terrain](hex-terrain/README.md) | 无源美术的 3D 六边形世界：`mesh.hexterrain` 配方 |
| [topdown-procmap](topdown-procmap/README.md) | 俯视角程序化地图：噪声大陆 + 生物群系 splat + 河湖 + 植被点缀与平移浏览 |
| [procgen-nature-quality](procgen-nature-quality/README.md) | 近景程序化树/灌木/崖石材质画廊：`tex.tree_atlas` / `tex.moss` / cliff 造型 |
| [hex-terrain-3d](hex-terrain-3d/README.md) | 可交互 3D 六边形地图：高程台地与悬崖、水面、河流、道路、城墙与地物、战争迷雾、单位寻路、程序化地图生成、存档、相机操控与笔刷编辑 |
| [hex-planet](hex-planet/README.md) | 球面文明竞赛：探索、城市、粮食/金币/科研、建造与奇观胜利；economy + tactics 图拓扑 + production + ECS |
| [terrain-preview](terrain-preview/README.md) | 直写交换链的 3D 地形预览：三种侵蚀 + 河湖水面 + 自动抓帧 |
| [terrain-gallery](terrain-gallery/README.md) | 三个固定 seed 在相同生成参数、光照与材质下的并排对比 |
| [mesh-modifier-lab](mesh-modifier-lab/README.md) | 13 种网格变形变体并排对照：类型化修饰图（bend / twist / FFD / 切面 / 样条 / 声波）、雕刻笔刷、粘液回弹、Mesh Fit、顶点编辑器 |
| [mesh-contact-fusion](mesh-contact-fusion/README.md) | 接触带融合：静态 `mergeStaticMeshes`（默认关 / 可选开）与实时 `MeshAdhereLive` 并排对照 |
| [pipe-generator](pipe-generator/README.md) | 交互式样条管道工具：控制点编辑、局部粗细、封盖、闭合与网格精度 |
| [spline-tube-lab](spline-tube-lab/README.md) | 无源网格生成：样条路径驱动管道 / 带状体 / 自定义截面挤出，含开放与闭合回路、分块、分布采样与行进帧 |
| [night-city](night-city/README.md) | 自动街区与新版路网结合的夜间都市：SCAD 高楼、发光窗户、路灯、信号灯与人行道 |
| [automatic-bridge](automatic-bridge/README.md) | 自动桥梁：十种桥型共用起终点、尺寸与可编辑构件计划，含桥墩、护栏、缆索和桁架（`mesh.autoBridge`） |
| [procedural-road](procedural-road/README.md) | 程序化多层立交：截面挤出道路/桥墩/标线/导航逻辑叠加（`mesh.roadNetwork`） |
| [mesh-impact-lab](mesh-impact-lab/README.md) | Box3D 命中事件驱动网格塑性冲击：法向冲量 → 形变会话 → 重新上传 |
| [geometry-stroke-lab](geometry-stroke-lab/README.md) | 几何笔刷轨迹：quad / 三棱柱 / 立方体截面、平面与空间输入、最小间距过滤、撤销、CPU 生成 + GPU 上传 |
| [terrain-stamping](terrain-stamping/README.md) | 地形盖章：旋转印章、距离遮罩、对比度、阶地、平滑与热力核，含 Pcg GTS 雪 / 雨 albedo 分支 |
| [terrain-smooth-mountain](terrain-smooth-mountain/README.md) | 山体融合：普通 max 与 SmoothRaise 对比，手工高度图和 CPU 模型烘焙 |

## 渲染与效果

| 示例 | 演示能力 |
|---|---|
| [galaxy](galaxy/README.md) | 程序化旋涡星系：三维星点、四条旋臂、暖色银核、尘埃带与交互观测 |
| [outline](outline/README.md) | 屏幕空间描边（G-buffer 深度 + 法线） |
| [waterfall-demo](waterfall-demo/README.md) | 瀑布流动着色器（条纹 / 湍流 / 泡沫） |
| [silpom-ssdm-compare](silpom-ssdm-compare/README.md) | 平面 SilPOM vs SSDM：硬砖 heightfield、轮廓挤出与 FragDepth 取舍对比 |
| [virtualgeometry](virtualgeometry/README.md) | 虚拟几何体：cluster DAG + GPU 剔除 + 软件光栅化（Vulkan/WebGPU） |
| [atmospheric-fog](atmospheric-fog/README.md) | 大气 froxel 体积雾：最小的完整渲染路径与参数调试 |
| [realtime-fog](realtime-fog/README.md) | MAC 流体雾 + SceneWind + 球体交互器，同步到 froxel 合成 |
| [flame-jet](flame-jet/README.md) | 火焰射流：白热火芯、橙红火舌、火星与烟雾 |
| [unity-vfx-port-lab](unity-vfx-port-lab/README.md) | Unity 开源 VFX 意图移植 Phase 1–3：bonfire / portal / fireworks / flipbook / ribbon |
| [particle-playback-lab](particle-playback-lab/README.md) | 粒子回放实验室：确定性播放、版本化多发射器与视觉验证 |
| [unit-surface-effects](unit-surface-effects/README.md) | 26 种单位表面特效：同模型参考、材质/发光/附加几何分层、逐项时间序列对照 |
| [attack-vfx](attack-vfx/README.md) | AttackVfx 综合演示：一份配方覆盖 mesh/trail/particles/camera/distortion/decal/audio/prefab，anticipate→impact→release，三套 elemental skin 自动轮播 |
| [bullet-time](bullet-time/README.md) | 狙击精英式子弹时间：打断流程、慢放跟弹、穿墙 X-ray 命中高亮后恢复 |
| [rendering-chain-lab](rendering-chain-lab/README.md) | 渲染链运行时对比：TAA / SSR / RTGI 与自动反射链开关（Space / R） |
| [lighting-showcase](lighting-showcase/README.md) | 光照展示：环境光、有向光 CSM、聚光灯 perspective 阴影、彩色发光体，以及可选硬件光追 / 便携反射链 |
| [modern-balcony](modern-balcony/README.md) | 现代阳台：SCAD 固定建筑、程序化花园、两款骨骼动画猫、大气天空与硬件光追 / 便携反射 |
| [scad-living-room](scad-living-room/README.md) | SCAD 原创现代客厅：暖光、PBR 家具、CSM / 局部阴影、体积光、AO / SSGI / SSR / TAA 与默认硬件光追探测 |
| [scad-music-box](scad-music-box/README.md) | SCAD 八音盒：铰链盖、发条桶、销钉滚筒与音梳机械传动，PCM 拨弦同步演奏 |
| [shader-live-preview](shader-live-preview/README.md) | 实时 GLSL 预览：编辑 `shaders/preview.frag` 保存即热重载 |
| [vortex-cloud](vortex-cloud/README.md) | 仰视天空体积漩涡：人物岩脊、巨大云墙、暖光风眼与实时调参 |
| [tornado-lab](tornado-lab/README.md) | 参数化体积龙卷风：Shader、粒子碎屑和原生曲线轮廓 |
| [blade-whirlwind](blade-whirlwind/README.md) | 可复用世界空间剑刃旋风：攻击触发、生命周期、深度遮挡和可替换样式 |
| [sword-slash-trail](sword-slash-trail/README.md) | 武士挥刀：刀根/刀尖轨迹追踪 → 扇形弧面 Ribbon → 刀光遮罩拖影 |
| [ultra-elements](ultra-elements/README.md) | Ultra Elements 39 法术参数化 VFX 实验室：上游 params/ranges/presets + 原生粒子/闪电/网格表现 |
| [virtual-texture-blending](virtual-texture-blending/README.md) | 虚拟纹理材质混合：常驻虚拟页 + fallback 槽与无缝 gutter |
| [ink-combat](ink-combat/README.md) | 中国风水墨攻击：弧形刀光、飞白、墨滴与蚀散 |
| [ink-arena](ink-arena/README.md) | GPU 表面喷墨：片元着色器向持久 RGBA8 画布绘制 |
| [uv-texture-paint](uv-texture-paint/README.md) | 点击网格经 Box3D 三角形命中映射回模型 UV 并绘制贴图 |
| [tensor](tensor/README.md) | 张量编译管线：策略网络 / conv / SDPA / 批量模拟（纯计算） |
| [gpu-formation](gpu-formation/README.md) | 纯脚本 GPU 阵型：`eve.TF()` 齐次 matmul 部署 + compile 软追逐与阵型 morph |
| [glass-crystal](glass-crystal/README.md) | 透明光学实验室：同材质水晶立方体、八面体与球体，双界面折射、Fresnel、厚度吸收、全内反射与 RGB 色散 |
| [interior-mapping](interior-mapping/README.md) | 无室内几何的室内映射：预投影 Atlas、切线空间射线–AABB、伪透视缩放、过程化家具遮挡与掠射菲涅尔 |
| [triplanar-decal](triplanar-decal/README.md) | 三维投射贴花：局部空间三平面混合解决单轴投射在立面上的拉伸，含混合锐度对照 |

## 工具与扩展

| 示例 | 演示能力 |
|---|---|
| [script-rule-provider](script-rule-provider/README.md) | 只写脚本接管原生扩展点：`eve.provider.publishFor` 回答 `IVehicleDamageModifier`，启动自检打印 `SCRIPT_RULE_PASS`（判据 J-1） |
| [composable-editor](composable-editor/README.md) | 可组合编辑器 SDK：C++ Workspace、动态面板、MVVM、ECS，以及游戏/编辑器共享运行时 |
| [scene-editor](scene-editor/README.md) | 可组合场景编辑：场景树、选择与属性联动 |
| [scene-builder-game](scene-builder-game/README.md) | 游戏内嵌场景建造：运行时可组合的场景编辑会话 |
| [level-designer](level-designer/README.md) | 原生 Terrain & Scene Studio：地形笔刷、嵌套建造块和库、精确静态网格碰撞、动态物体与人物物理试玩 |
| [terrain-editor](terrain-editor/README.md) | 运行时生成的地形编辑器：Viewport 内嵌 3D、笔刷、轨道相机 |
| [voxel-catalog-editor](voxel-catalog-editor/README.md) | MagicaVoxel 风格体素雕刻：占用网格与撤销 |
| [editor-api-v2](editor-api-v2/README.md) | Editor API V2 同构演示：游戏注入命令，玩家通过 discovery → plan → execute 建造场景 |
| [animation-clip-editor](animation-clip-editor/README.md) | 动画剪辑编辑示例：用 UI 无关编辑器 SDK 组装项目专属工作区 |
| [audio-source-editor](audio-source-editor/README.md) | 音频源编辑示例：用 UI 无关编辑器 SDK 组装项目专属工作区 |
| [biome-rules-editor](biome-rules-editor/README.md) | 生物群系规则编辑示例：用 UI 无关编辑器 SDK 组装项目专属工作区 |
| [combat-action-editor](combat-action-editor/README.md) | 战斗动作编辑示例：用 UI 无关编辑器 SDK 组装项目专属工作区 |
| [combat-arena](combat-arena/README.md) | 动作战斗竖切：移动/闪避/伤害/锁定与敌人近距攻击的组合烟测 |
| [companion-tactics](companion-tactics/README.md) | 队友协作战术沙场：原生 AI 状态机、能力评分、治疗预约、保护吸伤、动态站位与玩家指挥 |
| [post-patrol-reinforce](post-patrol-reinforce/README.md) | 岗哨编制 / 小队巡逻意图 / 阵亡后延迟补员请求（`eve.Roster`） |
| [squad-boss-3d](squad-boss-3d/README.md) | 3D 四人打 BOSS：EQS 站位/躲避、GAS 玩家技能、多队友协同（治疗预约/指挥/原生 AI） |
| [procgen-script-editor](procgen-script-editor/README.md) | 宿主封装 Squirrel generator（`generators/forest.nut`）的程序化生成编辑器 |
| [ui-theme-editor](ui-theme-editor/README.md) | UI 主题编辑示例：组装命名 Theme 工作区 + 实时预览 |
| [material-editor](material-editor/README.md) | 材质编辑器：高层脚本创建、复杂测试球、模型导入、可切换天空盒与 IBL、完整参数及撤销保存 |
| [ai-stage](ai-stage/README.md) | AI 空舞台：scene_director 搭台 kit + MCP，供 Agent 摆物 / 调光 / 截图 / 质检 |
| [blender_hot_reload](blender_hot_reload/README.md) | Blender 保存 → GLB → `SceneLoader.load` → 卸载旧 SceneHost 的热重载往返 |
| [model-converter](model-converter/README.md) | 驱动 Blender 把 OBJ 转换成 GLB 并回载（modelconverter 插件） |
| [archspace-editor](archspace-editor/README.md) | 户型文档烘焙：房间 / 走廊 / 门 / 窗 / 家具 → 带开洞的渲染器中立网格，经 `gfx.newMeshFromArrays` 上传 |
| [archspace-floorplan](archspace-floorplan/README.md) | 完整户型：客厅 / 卧室 / 卫生间 / 厨房 / 门厅 + 多门窗与家具，鸟瞰烘焙截图 |

## 插件与脚本包（不是 eve run 项目）

这些目录由 CMake、`eve run -r` 或其它工具单独驱动，不参与 `smoke_examples.sh` 的帧循环契约；
`scripts/check_examples.py` 的 `NON_RUNNABLE_EXAMPLES` 是它们的唯一登记处。

| 示例 | 演示能力 |
|---|---|
| [native-plugin](native-plugin/README.md) | 原生插件：用 SDK 编译动态库，脚本直接调用 |
| [live2d-backend-plugin](live2d-backend-plugin/README.md) | Live2D 后端替换骨架：不改游戏脚本换 Cubism 运行时 |
| [agent](agent/README.md) | Squirrel 强化学习：定义环境、训练策略、选择动作与回放（C++ 侧 `eve.Agent`） |
| [economy](economy/README.md) | `eve.Economy` 无窗口脚本演示：采集循环与满仓浪费（`eve run -r`） |
| [shader_effect_package](shader_effect_package/README.md) | 打包式 shader effect 资产包（`effect.vert` / `effect.frag` + `parameters.json`） |
| [particle-effects](particle-effects/README.md) | 粒子特效 JSON 资产包：fire / smoke / impact / trail / weather / bonfire / portal / fireworks / flipbook / ribbon，供 `newEffectFromFile` 加载 |
| [surface-fluid-dynamic](surface-fluid-dynamic/README.md) | C++ 侧表面流体参考实现（确定性 CPU 解算） |
| [workspace-recipes](workspace-recipes/README.md) | 编辑器 Workspace 配方目录：嵌套薄壳入口，指向完整领域编辑器示例（本身不参与 smoke） |

## 与设计目标对照

想理解这些示例在证明引擎的哪些设计主张，见根目录 [Readme.md](../Readme.md) 的「设计思路」状态表；
开发者体验类的设计价值（热重载、快照、暂停调试、AI/MCP）集中在 `devlab` 与 `ai-stage` 中体现。

| [impact-arena](impact-arena/README.md) | 三波动作竞技场：通用战斗结算、轻重攻击、闪避与伤害飘字 |
| [house-collapse](house-collapse/README.md) | Voronoi 房屋预破碎、分阶段坍塌、保存播放与体积烟尘 |

## Scenes migrated from screenshot tests

| Example | Description |
|---|---|
| [stylized-water-shore](stylized-water-shore/README.md) | Shore rocks, reeds, jetty and animated stylized water; four views and material layers |
| [procedural-render-gallery](procedural-render-gallery/README.md) | Original tree, bush, L-system, hex planet and skyscraper screenshot recipes |
| [dual-grid-material-gallery](dual-grid-material-gallery/README.md) | Seven offline dual-grid material previews with a native baker, moved out of tests |

These examples replace 15 visualization cases that primarily exported pictures
or required an opt-in output environment variable. Native-only construction and
material bakers live beside their examples and are opt-in build targets.
Tests with actual regression assertions remain in `test/`: castle mesh groups
and image occupancy, decal material/projection behavior, planar-reflection pixel
coverage, water animation differences, and grid semantic-color matching.

- [laser-weapon](laser-weapon/README.md) — HELIOS 激光武器：蓄能、光束与命中火花。

| [pottery](pottery/README.md) | 截面旋转花盆、缸、碗、盘碟，五套程序化陶瓷 PBR 材质与高度混合 shader |
| [cabinet-generator](cabinet-generator/README.md) | 参数化柜子：四种 PBR 风格、柜门、抽屉、层板与柜脚 |
