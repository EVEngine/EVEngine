# 首轮实跑：Codex 创建 2D 收集游戏

2026-12-21。**两侧都交付了可运行游戏，并通过外部脚本的基础玩法复测；本轮没有支持“EVEngine 更省时或更省 token”的假设，但不能据此宣布正式胜负。** 这是每侧一次的探索性 pilot，期间发现了评测环境配置差异和计时监督中断；两侧均超出 token 预算，画面尚未盲评。不要将下表换算为对外宣传的引擎优劣倍数。

## 实际测量

共同条件：`gpt-6.1-sol`、reasoning `low`、Codex CLI `0.163.0-alpha.11.1`、空项目、同一地图/速度/敌人/金币规则、无外部资产、单 agent、同机顺序执行。Game creation usage 不含协调者/验收者的模型消耗、下载安装、环境排障或交付后的外部复测；因此不是整场实验的总费用。Godot 为官方 `4.8.stable.official.6b1d9928d`，EVEngine 为官方 Linux SDK `0.7.2`，没有使用工作区未提交的材质改动。

| 指标 | Godot + Coding-Solo MCP | EVEngine + 原生 MCP |
|---|---:|---:|
| 创建会话总耗时（包含 agent 自测/修复/README） | 344.212 秒（5 分 44 秒） | 约 869.2 秒（14 分 29 秒）* |
| 输入 tokens（含缓存） | 516,354 | 5,705,645 |
| 其中缓存输入 | 482,109 | 5,576,534 |
| 非缓存输入 | 34,245 | 129,111 |
| 输出 tokens（含 reasoning 子集） | 12,618 | 24,254 |
| 总 tokens：input + output | 528,972 | 5,729,899 |
| 20 万 token 预算内 | 否 | 否 |
| 基础玩法验收区域 | 8 / 8 | 8 / 8 |
| 外部脚本抽样检查 | 13 / 13 | 13 / 13 |
| 新进程启动与原生截图 | 有 | 有 |
| 生成会话中人工救援 / 人工改游戏代码 | 0 / 0 | 0 / 0 |
| 开始生成前 MCP 初始化失败 | 0 | 2 次（其中 1 次为诊断重试） |
| 组织者修正 MCP 环境配置 | 0 | 1 次 |
| 画面盲评分 / 实际金额 | 未测 / 未知 | 未测 / 未知 |

\* EVEngine 外层计时监督意外以 SIGTERM 143 结束，Codex 子进程继续完成并写出完整 `turn.completed.usage` 和最终回复。869.2 秒由事件日志创建时间到最后事件写入时间恢复，**不等于一轮完整、无中断的 monotonic 计时结果**；原监督的 receipt 记录停在 791.849 秒。中断原因未查明，不归因于引擎。

缓存输入是 input 的子集，reasoning 是提供方记录的 output 子集，都不重复相加。缓存和非缓存价格不同；本报告没有账单或经核实的适用价格，因此**总 token 比不是费用比**。首次呈现、首次可玩、首次独立验收时刻及 active time 未可靠采集，保持 unknown，不用会话总耗时冒充 TTA。没有采集帧时间、RAM/VRAM 或包大小，不能评价运行性能。

机器使用软件渲染：Godot Compatibility/OpenGL llvmpipe，EVEngine Vulkan Lavapipe。后端不同且没有硬件 GPU 验收；本轮只能观察创建工作流，不能比较图形后端性能。原生截图均为 960×640。

## 功能与画面证据

外部验收在冻结交付物的副本上进行，不修改生成游戏代码：Godot 通过正常 Input actions/按键驱动，EVEngine 通过 XTest 的普通键盘事件驱动；两侧均读取实际运行状态，捕获各自引擎的原生画面，没有通过赋值 HP、金币或位置让游戏通过。验收脚本由本次协调者编写，属于独立于生成会话的测试，不是独立第三方认证。

13 条检查覆盖初始 HP、移动、中央墙碰撞、运动后重开、金币不重复、十币胜利、胜利冻结、胜利后重开、追击、伤害冷却、HP 序列、死亡失败、完整重开。它们是任务卡的基础功能抽样检查，不是穷尽测试、玩家体验评审或完整引擎质量证明。生成者自测还包含边界、方向键/对角线及重开按钮等检查；自测与外部复测记录分开保存。

- [Godot 外部检查与观察值](godot-checks.json)
- [EVEngine 外部检查与观察值](evengine-checks.json)
- [机器可读观察结果](metrics.json)

Godot 初始状态：

![Godot 原生视口初始帧](godot-initial.png)

EVEngine 初始状态：

![EVEngine 原生 readback 初始帧](evengine-initial.png)

两侧胜利状态：[Godot](godot-victory.png) / [EVEngine](evengine-victory.png)。画面风格由各自 agent 选择；这些截图未匿名随机交给三名独立评者，因此不填写视觉分，也不从字体选择推断引擎能力。

## 观察到的摩擦与价值

1. **EVEngine 已能从空项目交付这类游戏。** 原生状态观察、截图及 `persist` 游戏状态支持了可检查的交付。它的价值需要以实际闭环证明，工具数量本身不是价值指标。
2. **Play 协议发现有明确成本。** `eve_play` 的 MCP `inputSchema` 只声明通用 `request: object`，没有描述内部的 `schemaId`、`schemaVersion` 和各操作字段。轨迹记录了字段/版本错误，随后 agent 查 SDK、二进制字符串并修正 `game.agent.json` 的 `entry`、`kind` 等字段。这些是本轮实际发生的发现/纠错成本。
3. **合成输入与轮询存在互操作问题。** Agent 使用 `keyboard.isDown` 实现合法游戏输入。MCP 输入注入回执成功，但本轮未驱动相应按键轮询行为；普通 X11 输入能驱动同一游戏。Agent 转而使用 XTest，保留原生 MCP 做只读观察和截图。此观察需单独最小复现后再修引擎，不能从一例推导所有输入路径均失效。
4. **生成的玩法也需要验证。** EVEngine agent 发现并修复了敌人绕墙的 waypoint 选择错误；一次自测路线控制发生超时，随后调整测试控制容差并重跑。保留两次日志，最终由外部脚本复测胜利。这属于生成代码/测试控制的修复，不能全算作引擎问题。
5. **上下文与观测输出值得治理。** Godot MCP 的工具清单为 14 项 / 紧凑 JSON 4,967 bytes；EVEngine 为 175 项 / 60,166 bytes。这是工具描述体积，不是 tokenizer 测量，也不能单独解释总 token 差异。最终 Codex 记录的配置 MCP 调用分别为 4 次（failed 状态 1 次）和 39 次（failed 状态 7 次）；EVEngine 游戏运行时另经 TCP 记录 1,096 次调用、6 个 error envelope，大量为自动玩法轮询。Godot 自测在 GDScript 内直接读取状态，调用路径不同，**这些计数只用于诊断，不作跨引擎 RPC 排名**。部分结构化 `invalid-transition` 回执未被 Codex 标成 failed，不能把 failed 计数当全部错误。

## 评测器问题与下一步

首轮存在三项必须披露的评测器问题：

- 直接 MCP preflight 能成功，但 Codex 实际启动 MCP 时过滤了显示环境变量。首次 Godot 运行没有显式转发；EVEngine 初始化失败后才修正。因此配置不是完全配对，失败被归入组织者配置问题，未从原始记录抹除。外部 EVEngine 验收脚本还修正过一次“窗口标题一定等于配置 title”的假设；失败记录保留，游戏源码未改。
- 20 万 token 只有提示词约束及整轮结束后的 usage 检查，没有实时硬截停。本轮两侧都不能算预算内成功。计分器已补充 token/墙钟预算资格检查及边界测试，预算未知不能被判成功；正式实验仍须补真正的运行时预算监督。
- 监督进程中断后只保留了部分计时 receipt；正式实验应在启动时持久化时钟锚点，持续写出监督状态，并验证父进程中断后的停止/恢复行为。

据此建议先完成以下小范围修复，再扩大到 A/B/C 的 12 次 pilot；这些修复尚未实施到引擎：

| 优先级 | 改进 | 可验证完成条件 |
|---|---|---|
| P0 | MCP schema 和 SDK 配套协议示例 | 仅用 SDK + 工具描述，新 agent 无需猜字段或扫描二进制，能执行 status/observe/input/capture |
| P0 | MCP 输入与键盘轮询/事件的互操作 | 同一脚本比较原生注入和 OS 输入的按下、持续、释放、重开行为，覆盖 stdio host 与 runtime TCP 路径 |
| P0 | 评测器显示、计时、预算预检 | 两侧同一配置通过 Codex 本身预检；断开监督有可验证的终止记录；超预算不能继续算成功 |
| P1 | 分阶段工具发现与精简观察输出 | 全量/精简工具清单消融，保留同等功能验收，实测 token，而不是因工具多就认定更差 |
| P1 | 统一闭环操作与记录 | 创建、启动、输入、观察、原生截图、冷启动都有可重放记录，减少 agent 自写胶水客户端 |

后续用 C（程序化庭院）验证 EVEngine 的特定内容能力，用 E/F 验证维护价值。不能用本轮简单 2D 任务替代这些维度，也不能因为 EVEngine 这轮 token 较多就推导所有任务都更差。

## 本机复核与交付物

详细原始会话含本机路径，仅留在 `.local-debug/`（gitignored），没有提交会话或认证文件。以下链接需保留本机证据目录；对外复现须先脱敏并归档，不是只凭几张 PNG 就能复现：

- [冻结任务、版本和偏差记录](../../../../.local-debug/agent-game-pilot/configuration.json)
- [完整测试启动与验收脚本](../../../../.local-debug/agent-game-pilot/setup/)
- [Godot 交付项目与 README](../../../../.local-debug/agent-game-pilot/runs/A-01-godot/project/README.md)
- [EVEngine 交付项目与 README](../../../../.local-debug/agent-game-pilot/runs/A-01-evengine/project/README.md)
- [Godot 实测会话记录](../../../../.local-debug/agent-game-pilot/runs/A-01-godot/execution.json)
- [EVEngine 恢复计时及原始 usage](../../../../.local-debug/agent-game-pilot/runs/A-01-evengine/execution-recovered.json)

Godot MCP 固定提交 `1209744fad78f3998f98c7394fd0f6ef50da5281`；EVEngine release 提交 `b7f3d904a1e4b57d962126581c0d393d11f45707`。SDK 压缩包哈希与官方 SHA256SUMS 一致，下载包及项目哈希留存在本机证据。公共报告和图像的 [SHA256SUMS](SHA256SUMS) 可校验传输一致性，不代表第三方认证。

`metrics.json` 使用独立 schema `evengine.agent-game.pilot-observations` v1，是只读观察数据；未知字段不构成新增计分规则，版本变化需显式转换。它不符合正式 `run.v1` 输入格式，不得直接导入 `score.py report`，也不能将 unknown active time 填成 0 来绕过校验。

本次仅修改评测文件与记录，未更改引擎 API、模块、持久化格式或生命周期；没有架构规则例外。计分器 8 项测试通过；新增报告的两侧 13 条外部检查通过。源码总门禁 `make check` 仍因系统 Python 缺少 ruff 而未运行完成；本轮没有声称引擎全量构建/CI 或 GPU 验收通过。

环境转发依据：[Codex 官方 MCP STDIO 配置文档](https://learn.chatgpt.com/docs/extend/mcp?surface=cli)；usage 采集依据：[Codex 官方非交互 JSON 事件文档](https://learn.chatgpt.com/docs/non-interactive-mode)。本轮环境错误由实际子进程环境与 SDL 日志确认，不仅依据文档推测。
