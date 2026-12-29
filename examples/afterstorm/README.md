# AFTERSTORM · 最后一班空邮

暴雨后的浮空修理站。你是机械师 Mara：回收材料、恢复供电、重建通往码头的桥梁，
修好邮政飞艇 Skylark，把困在岛上的信送出去。

这是 [#820](https://github.com/EVEngine/EVEngine/issues/820) 的小型完整游戏切片。
重点是 AI 完成美术制作、场景装配、引擎系统组合和实际试玩迭代，而不是单独展示某个 API。
游戏为英文界面，无限时、无战斗；两份遗失邮件是可选收集目标。不宣称已完成整个路线图。

![修好的桥连接两座浮岛](evidence/bridge-open.png)

## 运行

从仓库根目录：

```sh
eve run examples/afterstorm
# 已配置源码构建时：
make run/win32-debug GAME=examples/afterstorm
# Linux / macOS 换为 run/linux-debug / run/macosx-debug
```

使用完整桌面 SDK，窗口 1280×800。图片、字体、声音均随目录提供，无联网资源依赖。
直接进入该目录执行 `eve run` 也可运行。Windows 可双击 `play.cmd`（要求 `eve` 在 PATH 中）。
Linux 无头验证按根 AGENTS.md 配置 Vulkan ICD、Xvfb 和空音频设备。

## 操作与流程

- Enter 开始；WASD / 方向键行走；E 与附近目标交互。
- 发电机面板：左右选择，增加/减少用上下，E 启动，Escape 返回。
- P 暂停，M 静音，R 从开场重新开始。R 会清除本次进度。
- 回收西岛两个铜线箱，在北侧发电机服务面调校 **压力 2 / 流量 1 / 火花 3**。
- 收集两个木料捆，通电后在云隙西侧绞盘修桥；等待桥架好后通过。
- 东岛取回电池，带回工坊修复升力核心，再到飞艇登艇离开。
- 两个较小的箱子装着可选邮件。完整通关不要求收齐。

目标与库存显示在顶部，进入交互范围会出现 E 提示。材料只消费一次，错误调校不会扣材料。
没有存档槽、热重载或原生世界 checkpoint 支持；R 提供完整的新会话。

## 实际组成

- **地形与场景**：独立的手绘地面层、建筑、发电机、桥、飞艇、拾取物和灯具；
  不是一张包含所有交互物的背景画。`scripts/island.nut` 声明稳定 ID、位置和碰撞轮廓。
- **角色**：独立生成并处理的四方向、每方向四帧行走动画；按脚底深度排序。
- **物理**：原生 Box2D World 拥有玩家位置、岛边界、设施阻挡和桥口门禁。
- **交互**：原生 SensingWorld 按标签查询近距离候选；稳定 ID 对应场景对象。
- **物品**：原生 Inventory Bag 拥有材料和邮件数量；脚本检查加入/移除的实际数量。
- **表现**：通电后灯具亮起、残雨减弱；桥体出现并解除物理阻挡；修复音效、环境声、
  飞艇浮动与离岛动画、开始页和完成页。

美术由内置 ImageGen 生成，先画地形和装饰参考，再分别生成设施与角色。
透明处理、拆帧和严格 QC 使用 generate2dsprite 工作流。全部提示词保留在 `assets/*.prompt.txt`；
来源与声音说明见 [assets/README.md](assets/README.md)，尺寸 QC 见 [asset-qc.json](evidence/asset-qc.json)。

## 验证

```sh
python scripts/check_examples.py
MIN_RUN_SECONDS=2 RUN_SECONDS=6 EVE=/absolute/path/to/eve bash scripts/smoke_examples.sh afterstorm
eve run --mcp-port=7539 examples/afterstorm
# 另一个终端：
python examples/afterstorm/verify_play.py 7539
# 再跑一遍，经过两个邮包但不拾取，验证零邮件离岛：
python examples/afterstorm/verify_play.py 7539 --skip-mail
```

Windows 烟测使用 Git Bash，EVE 填正斜杠格式的 exe 绝对路径。验证脚本复用仓库 `ai-game`
TCP 客户端，通过 `game.agent.json` 声明的动作移动、交互和推进真实帧，检查：材料不足、
未修桥碰撞门禁、重复拾取、暂停、错误调校恢复、三项修复、全部邮件、起飞、结尾和重开。
没有通过传送、增加背包物品或直接写进度过关。截图沿用当前调试面板的显示状态。

零邮件路线检查结局邮件数为 0，收据和截图使用 `-no-mail` 后缀。
完整请求/观测收据与通过的原生证据会话见 [playthrough.json](evidence/playthrough.json)。
截图均来自引擎 readback；自动路线的模拟时长不能作为首次玩家游玩时长。
`eve_input_batch` 注入的 SDL 事件不更新本 SDK 的 `Keyboard.isDown` 轮询状态，因此自动
流程使用正式 Play 动作，不把注入回执当作真实键盘操作证据。

## 所有权与范围

`simulation.nut` 拥有单个会话，Box2D 是位置真源，Bag 是库存真源；画面和
`afterstorm_observation` 都是只读投影。Sensing 仅保存固定交互点和稳定 ID。
主线程注入 dt，固定 60Hz；长帧最多累积 0.1 秒，不承诺跨平台位级回放一致。
R 替换整个会话，原生包装器随旧会话释放；退出停音并释放资源。

本例沿用已有引擎模块。发电机感知点由版本化场景文件提供，游戏状态仍由当前会话持有。

## #820 交付基线

| 已合入的工作 | 运行证据 | GitHub CI |
| --- | --- | --- |
| [#847 初版游戏](https://github.com/EVEngine/EVEngine/pull/847) | Windows 桌面 SDK 完成三项修复、收齐两封邮件、离岛并重开。仓库保留了[开发记录](evidence/VALIDATION.md)和[动作收据](evidence/playthrough.json)。 | Source quality、Linux 通过。 |
| [#878 可选邮件回归](https://github.com/EVEngine/EVEngine/pull/878) | PR 记录了 macOS 桌面 SDK 上零邮件与两封邮件两条完整路线。两条路线均检查离岛和重开。 | Source quality、Linux、Native video and audio contracts 通过。 |

两个 PR 的 Windows 和 macOS CI 作业均跳过。桌面试玩由各 PR 单独验证。
初版记录了一次概念确认；确认后由单个 Agent 开发，未记录开发耗时。
已知失败包括 SDL 注入事件未改变键盘轮询状态，以及最初的自动路线被发电机碰撞体挡住。
实际键盘端到端验证仍待补齐。

### 在场景中移动发电机服务点

从仓库根目录，通过稳定 ID 查询或移动发电机的交互中心（地图像素）：

```sh
python3 examples/afterstorm/service_point.py generator
python3 examples/afterstorm/service_point.py generator --set 695 395
```

查询结果包含当前点和可编辑的服务面范围。工具先验证候选坐标，再原子替换
[service-point.json](service-point.json)。未知 ID、非有限坐标或超出服务面的请求返回非零退出码，
保留原文件。此格式使用 `afterstorm.service-point`、版本 1，严格拒绝未知字段及其他版本。
旧版示例升级时须同时带上随项目分发的场景文件；玩家没有需要迁移的存档。

启动游戏或按 R 重开时，游戏读取该点并注册到 SensingWorld。发电机精灵和 Box2D 碰撞体仍使用
岛上原有的脚底锚点。用上文两条试玩命令验证改动后的通电、离岛和重开。场景编辑与试玩验收
分别在同一基线的独立工作树开发；各自的 PR 保存审查和 CI 结果。
