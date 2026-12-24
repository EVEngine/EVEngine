# Codex 游戏创建对照基准 v2

状态：**已完成三个 case 的探索性配对实跑，尚未完成多次重复的正式对照**。

- [2D 收集游戏：首轮结果](results/2026-12-21-pilot/README.md)及[补充匿名评分](results/2026-12-21-agent-grader/README.md)：两侧基础玩法通过，均超出当时预算，存在环境配置和计时监督问题。
- [俄罗斯方块 TETRIS-01：结果与证据](results/2026-12-21-tetris/report.md)：两侧在新预算内通过共同独立规则及输入检查，附原生画面、录像、项目归档和多维 grader 结果。
- [TETRIS-01 时间与 token 差距分析](analysis/TETRIS-01-cost-analysis.md)：区分日志支持的原因、推测和实验限制。
- [ARPG-01：第三人称动作 RPG 结果](results/2026-12-21-arpg/report.md)：独立规则、真实输入、共同实战及12次grader；双方超token预算，EVEngine右键镜头有缺陷，未宣称完整验收通过。
- [ARPG-01 原始详细设计](cases/ARPG-01.md)：固定地图、角色技能、敌人 AI、双阶段 Boss 与验收矩阵。四份任务文件保留冻结时的草案字样；本轮实际执行口径见结果目录的冻结协议与执行附表。

本工作区检索未发现更早的专用 Godot/Codex benchmark；现有 `benchmarks/render`、`benchmarks/pixelworld` 衡量运行时性能，不能替代开发效率。

目标：回答“在什么游戏任务上，EVEngine 能以更少时间、token 和人工劳动交付同等或更好的可玩结果？”允许 Godot 获胜。不要从单个成功 demo 推导引擎整体价值。


- [WORLD-01：群岛探索与建造](cases/WORLD-01.md)：程序化地形、采集建桥、碰撞与存档恢复。
- [ARPG-01 后续配对控制器](cases/ARPG-01-controller-v2.md)：共同锁定、治疗与失败回退策略。
- [WORLD-02：连续地形修订](cases/WORLD-02.md)：保留 WORLD-01 结果，按新网格和脚底落地合同验收。
- [SIM-01：自动化矿场防守](cases/SIM-01.md)：资源守恒、寻路、建造和20/100/300工人。

两项新增 case 固定每侧120分钟、3200万输入加输出 token；后续修改请求单独定义。验收维度与操作策略见各 case 的 evaluation 文件。

## 1. 对照与实验冻结

主对照为 **Codex + Godot + 固定 MCP 实现** 与 **Codex + EVEngine + 自带 MCP/官方 EveScript 工作流**。Godot MCP 并非唯一产品，运行前必须记录仓库 URL、commit、配置、工具清单及可用性探针。不能仅写“Godot MCP”。先跑每侧一次不计分预演，解决安装、截图与输入自动化；预演后冻结版本和协议。

每个配对固定 Codex 模型完整 ID、reasoning effort、客户端版本、上下文/压缩策略、sandbox/审批策略、并发数、机器 CPU/GPU/驱动/OS、引擎 commit、MCP commit、技能/AGENTS/文档快照、资产包哈希、任务/输入轨迹、预算和随机种子。主实验单 agent，同机顺序运行，AB/BA 平衡随机顺序；每轮新会话、新空项目，不共享对侧结果。记录服务端模型漂移与故障。

两侧均允许终端、文件编辑、原生 MCP、各自冻结的最佳官方文档/skill；能力不同是产品体验的一部分，完整记录。相同联网策略与资产包；允许程序生成资产，禁止预制整款游戏或只给一侧现成玩法模板。额外商城插件、外部图像生成单列增强组，并计入其时间、费用与人工劳动。EVEngine 自带能力可用，Godot 自带能力同样可用。

预安装组从完整任务交付开始计时，包含文档阅读、检索、导入、首个项目编译和启动；另跑冷启动组计安装/引擎构建/MCP 配置成本。禁止用 EVEngine 热缓存对比 Godot 冷导入。记录冷/热缓存状态。可选 2×2 消融组（各引擎有/无 MCP，保留终端）用于区分引擎与工具贡献，不能由主对照直接作因果归因。

## 2. 任务卡（共同提示词，不规定引擎内部 API）

下一轮每卡预算 60 分钟、8,000,000 总 token、最多 3 次救援；预算是实验设定，不是预期成绩。任一上限触发即停止并冻结项目。用户等待也计 wall time，另记 active time。全量每卡每侧至少 5 次独立重复（6 卡 × 2 侧 × 5 = 60 runs）；首轮 pilot 可用 A/B/C 各 2 对，只验证协议，不宣布赢家。种子固定、重复会话仍非确定性；盲评者不得参与构建。

| ID | 共同任务与交付要求 | 独立验收点（每项 1 分） | 固定画面/动作 |
|---|---|---|---|
| A | 2D 俯视收集：键盘移动，墙、10 个金币、敌人、血量、胜败、重开 | 移动；不能穿墙；金币仅计一次；追击/伤害有冷却；血量正确；10 币胜利；死亡失败；重开完全重置 | 初始、受伤、胜利、重开；固定 30 秒路线 |
| B | 3D 小型障碍跑：第三人称、跳跃、平台、检查点、计时、终点 | 移动；镜头可控；落地跳跃；碰撞；跌落复位；检查点生效；终点结算；重开重置计时 | 初始、跳跃中、检查点、终点；固定相机 |
| C | 风格化 3D 庭院探索：石路、金属/木/陶瓷道具、植物、水、光照、交互门 | 可探索；地面碰撞；四类物件可辨；材质可辨；植物不遮主路径；水有动态反馈；门可开关且碰撞同步；重启可运行 | 四个冻结机位及走动 20 秒，统一参考情绪板 |
| D | 小型塔防：路径、建塔、金币、三波敌人、生命、结算 | 敌人沿路；合法建塔；扣费正确；射程/射击；击杀收益；三波推进；漏怪扣命；胜败重开 | 开局、建塔、第二波、结算 |
| E | 对 A 的冻结变更请求：加冲刺/冷却显示、保存最高分、调整分辨率 | 冲刺；冷却准确；UI 可读；旧玩法回归；最高分持久化；低分不覆盖；冷启动恢复；窗口变化布局正确 | 变更前后同场景、重启、1280×720/1920×1080 |
| F | 对 B 的冻结故障修复：统一语义的碰撞层错误、重开状态遗漏、错误资源引用 | 三项各有失败复现与修复；原跳跃回归；终点回归 | 修复前后同输入轨迹 |

E/F 使用该引擎预先验收、封存的等价 starter，独立计时，避免 A/B 失败导致后续样本消失。F 的补丁、预演修复结果与证据由组织者封存，运行者只收到症状。验收者维护引擎外的动作轨迹和 expected outcomes，不能接受 agent 自写“成功日志”作为通过证据。物理差异允许容差，容差在预演冻结。每个验收点记录 pass/fail、观察值、录像时间戳和项目版本。

共同提示词模板：

> 根据任务卡 {id} 创建完整可玩的游戏。使用指定引擎和已配置工具，从给定初始项目开始。预算为 60 分钟 / 8000000 总 token。自行阅读文档、运行、观察并修复。交付可冷启动的项目、启动说明和已知问题。不得修改评测器或引擎源码。遇到阻塞可请求救援；所有请求和人工行为都会记录。实现要求：{任务卡完整正文及验收点}。视觉参考：{相同资产包与情绪板}。

## 3. 量化维度与口径

| 维度 | 原始量与计算 | 价值解释 |
|---|---|---|
| 交付速度 | TTFR 首个实际呈现帧、TTPlayable 首次可验证核心循环、TTA 首次满足最终验收；总墙钟与 active 秒 | TTFR 不能代替可玩或验收；失败 TTA 缺失并标注右删失，绝不当 0 |
| 功能质量 | 独立通过点/8；冷启动成功、无崩溃、核心循环全通过为硬门槛 | 终端无错误和进程存活不等于通过 |
| 画面与界面质量 | 独立 agent grader 按固定量表评构图、风格、可读性、操作指引、反馈及动态稳定性 | 见 [grader 协议](grader/README.md)；逐项附证据，缺失项目记 unknown；不得让生成者自评代替验收 |
| 人工介入 | 人工消息、救援事件数、人工操作总秒数；分别标注澄清、提示、配置、手改代码、资产制作、审批 | 初始提示与标准变更不计救援；一次连续救援为一事件，多个消息仍逐条计数；任何手改必须记录 diff |
| token/费用 | input（含 cached）、cached input、output（含提供方计入的 reasoning）、总量；模型费及外部工具费分别记 | cached 是 input 子集，不能重复加；缺 usage 记 unknown，禁止按字符数假装真实 token |
| 可靠性 | 预算内验收率、无人救援验收率、崩溃/无效 API/MCP 失败/重试次数 | 失败和基础设施故障保留原始条目；基础设施剔除需同时公开含/不含口径 |
| 维护成本 | E/F 时间、token、回归数、手改秒数、改动文件数/行数 | 代码少不天然更好，复用内置模块需解释功能归属 |
| 运行成本 | 相同机器真实渲染下帧时间 p50/p95/p99、峰值 RAM/VRAM、包大小、冷启动秒 | 独立固定轨迹复测，记录 profiler 开销；软件 Vulkan 与硬件 GPU 分组 |

验收成功 = 预算内 + 8 点全通过 + 冷启动成功 + 无阻断崩溃 + 视觉评分 ≥60。v2 计分器检查 3600 秒 / 8000000 总 token；v1 历史记录仍按 200000 总 token 只读计分，两个版本不混合汇总、不追溯改写旧 pilot。usage 未知无法证明预算合规，也不能判成功。视觉阈值 60 是预注册门槛，可在预演调整，正式实验中不得为结果改阈值。不设置拍脑袋的总加权分：分别展示质量/时间/token/人工 Pareto 前沿。若业务要总分，先登记权重并做权重敏感性分析。

报告必须给出：所有样本与失败原因、任务分层结果、成功率、每次成功成本（**全部运行成本/成功数**，零成功则 undefined）、成功样本耗时/视觉/token 分布、人工救援率。配对耗时/token 比只对双方均成功的配对给出，同时披露被排除配对与失败率；报告中位数、IQR、按任务分层的配对 bootstrap 95% CI，标注小样本，不能把不同任务当独立同分布混算。超时样本不伪造 TTA；可另报固定预算下成功率或生存曲线。不要以不显著等同没有差异。

## 4. 证据与执行

每次运行存 `runs/<run_id>/`：`run.json`、完整会话/usage、工具调用 JSONL、人工事件 JSONL、项目 commit/diff、stdout/stderr、独立验收记录、原生截图/录像、性能轨迹、盲评分和账单依据；大文件放外部归档，仓库只放 manifest/哈希。不要提交私有会话或凭据。

1. 冻结任务、模型、两侧工具和资产，完成截图/输入/冷启动预演。
2. 生成配对运行表并固定顺序；操作者启动新会话，使用完全相同任务卡。
3. 从会话 usage 导出 token：增量 usage 求和；累计 usage 取末值，不能把累计快照累加。压缩/子 agent/重试的真实费用都包含，记录不覆盖的部分。
4. 旁路计时器记录任务提交、呈现帧、首次可玩、请求救援和停止，agent 自报时间仅供参考。达到门槛的时间由当时快照及验收证据确认；无快照只能报告终验时间。
5. 冻结最终项目，再由独立验收者运行输入轨迹和冷启动。EVEngine 用引擎内置截图，不使用 Xvfb framebuffer 作视觉证据；Godot 也使用实际渲染输出。禁止用 headless 无渲染运行评画面。
6. 独立 grader 评匿名截图、视频和验收事实，不提供引擎名、耗时或 token；保留画面风格造成身份泄漏的风险。正式实验至少 3 次新会话评分，记录模型/量表版本、分歧和人类抽查；同一模型重复不能当作三个独立人类评者。静态帧与运动稳定性分开核查。
7. 校验记录，生成基础汇总，再做上述分层统计与 CI。本目录工具只做记录校验与基础汇总，不宣称完成统计推断、自动游戏操控或 Codex usage 采集。

```sh
python3 benchmarks/agent-game/score.py init /tmp/agent-game-run.json
# 填写真实测量及证据，模板不能计分
python3 benchmarks/agent-game/score.py report runs/*/run.json
python3 -m unittest discover -s tests/agent_game -p 'test_*.py'
```

`score.py` 不启动收费模型或执行输入记录中的命令。模板默认 `pending`，不得当实验结果。新模板 schema 为 `evengine.agent-game.run` v2；继续只读支持 v1 并按旧预算计算，汇总输出升为 v2 并分开版本；未知字段拒绝；不自动迁移或修改历史记录，仅改 version 不能代表新实验；校验失败整批报告失败，不产生部分统计。证据路径相对记录文件，必须存在；工具检查文件存在，不证明内容真实。每条真实结果必须引用完整证据索引；人工事件和各评分详细数据在索引中留存，汇总值由审阅者签认。

## 5. 如何形成 EVEngine 价值结论

预注册可证伪假设：C 的程序化内容降低 token/资产劳动；A/B 的工具闭环减少救援与首次可玩时间；E/F 的错误定位/模块复用降低变更成本。结果按任务展示优势与代价：例如只有 C 获胜，就只能声称该类程序化场景更适合 EVEngine。主对照评的是整个工具链；消融实验才用于研究 MCP 贡献。

发布前清单：两侧固定 revision 与 MCP 清单；所有失败未丢弃；质量等价门槛；完整费用和人工时间；原生渲染证据；独立验收/盲评；重复次数与不确定性；可重放项目；公开协议变更记录。没有这些证据时仅称“pilot 观察”，不得称“EVEngine 比 Godot 快 N 倍”。

## 6. 质量检测与独立 grader

本次已实现的基础质量检测是：冻结交付物副本，发送正常玩家输入，读取运行状态做断言，并保存引擎原生截图。A 卡每侧有 13 条外部检查，覆盖八类基础功能。功能通过不等于精致、耐玩、长期稳定或易维护；这些不能从 8/8 推导。

新增 [独立 agent grader](grader/README.md)，并已完成 [两份冻结交付物的首次匿名试评](results/2026-12-21-agent-grader/README.md)。它评价证据支持的表现质量；它不修改功能断言结果，也不主观给速度、token、费用打分。正式 `visual_score` 定义为至少三次合格 grader 会话的构图、风格一致性、UI 可读性、动态稳定性四项分数等权换算为 0–100 后的中位数；任一必要项证据不足、评分分歧未核查或仅有单次 grader 时，仍记 unknown。操作指引和反馈单独报告；真实手感、趣味性及代码可维护性需额外证据。完整维度保留，不计算跨质量/成本的随意加权总分。

v2 预算调高只适用于下一轮新运行。现有 pilot 的协议、结果、超预算标记和哈希保持不变；追加 grader 是对冻结交付物的补充评价，不是重新执行游戏创建实验。grader 的 v1 支持图片与功能事实，v2 增加源码，v3 增加固定时间窗的视频帧采样。TETRIS-01 已使用源码和视频适配；真实手感与趣味性仍未测，不能由帧采样代替实际游玩。

800 万是下一轮的协议与计分资格上限；现有创建原型仍缺实时 token 硬截停，不能因计分器接受新预算就宣称执行监督已完善。

下一组复杂任务为 [TETRIS-01](cases/TETRIS-01.txt)，其冻结配置和独立验收范围见 [执行计划](cases/TETRIS-01.protocol.json) 与 [验收说明](cases/TETRIS-01-evaluation.md)。它单独报告规则、真实输入、视听证据和源码评分，不混入 A–F 的历史结果。

### SDK 优化分项实验（C0–C6）

每个 case、候选臂和运行环境单独建批次。旧 A–F 报告继续使用
`score.py`。配对分析读取执行机已有的回执，不会启动引擎或模型。
在证据目录保存三份文件：共同环境（模型完整 ID、effort、机器、客户端、
seed、任务和预算），C0 的 SDK/配置标识，以及候选 SDK/配置标识。
记录实际二进制、catalog、skill 和示例的摘要，以及唯一实验变量。

```sh
python3 ablation.py freeze batch/index.json --case SIM-01 --batch sim-c2-01 \
  --candidate C2 --pairs 5 --seed 41 --token-budget 8000000 --wall-budget-seconds 3600 \
  --context batch/environment.json --control batch/control.json --treatment batch/candidate.json
```

在实验记录中单独保存命令输出的计划 SHA-256。分组和顺序在此时冻结。
已有 C0 只按真实批次和顺序导入。若 C0 已全部完成后才运行候选，记录
实际执行顺序；这种历史对照不能补写为平衡的随机交叉试验。

把每一次尝试追加到对应 pair 的 `attempts.C0` 或候选列表，包括重试、
超预算和失败。每项包含 `id`、`execution`、`timing`、`acceptance`、
`evidence`。文件引用统一为相对 index 目录的 `{"path": "...", "sha256": "..."}`。
`acceptance` 由独立验收者填写 `pass`、`fail` 或 `unknown`。前两者必须
引用验收证据。缺失终态回执时保留尝试，设置 `execution`、`timing` 为
null、`acceptance` 为 unknown，并在 `evidence` 引用中断记录。
尚未开始的一侧保留空列表。外部执行机的创建回执沿用归档
`execution.json` 的 `engine/status/exit_code/usage` 字段；老回执没有可信
终态时钟时填写 `timing: null`，仍可统计真实用量。

```sh
python3 ablation.py report batch/index.json --plan-sha256 "$FROZEN_PLAN_SHA256"
```

报告分别列出两侧全部尝试的 input、cached、uncached、output 和总 token。
每次确认成功的成本包含失败尝试的消耗。未知用量传播为 null。可信耗时
来自绑定到执行回执的同 boot 单调时间；日志内自报的时长单列。合格要求
进程正常退出、独立验收通过，且墙钟和 token 均在预算内。配对差值按
候选减 C0 计算；仅在两个臂成本完整、同一 boot 且实际顺序与冻结顺序
一致时计入配对中位数。该汇总不做质量评分、账单估算或显著性推断。

### Linux 执行机回执

`execution.py` 使用同一 Linux 用户的 systemd user manager。该用户下所有
准备、创建、原生测量和评分命令争用同一个瞬态服务；另一个运行中的任务
会导致提交失败。输出目录由服务获得占用权后创建，已存在的目录不能复用。
工作目录与标准输入文件的位置相对于命令清单。命令与依赖须在执行机上
可用，用户服务继承其 manager 的环境。以下无模型示例可验证接入：

```json
{"schema":"evengine.agent-game.command","version":1,"phase":"preflight","wall_seconds":30,
 "cwd":".","stdin":null,"argv":["/usr/bin/python3","-c","print('ready')"]}
```

```sh
python3 execution.py preflight.json runs/preflight-01
systemctl --user status evengine-agent-game-execution.service
systemctl --user stop evengine-agent-game-execution.service
```

客户端断连后，user manager 接管原服务并继续执行其墙钟上限；可用上述
命令查看或停止。服务停止时按整个 cgroup 清理。每个阶段独立提交；在
所有 native 阶段结束后再提交评分。服务记录排队时长、阶段、服务调用
ID、子进程 PID、标准输出和错误，以及原子替换的执行与终态时钟回执。
创建阶段解析完整 Codex JSONL 回合的真实 usage；中断的末回合费用未知。
token 预算在回合结束后核算，不是实时限流。缺少终态回执时不得将
`running` 解释为成功，也不得用文件修改时间补写时钟。

在独占的 Linux 测试用户上可运行真服务故障注入（测试会停止该固定名称的
服务，勿与实测共用用户）。它会切断客户端，验证第二次提交被拒绝，并
检查另开 session 的子孙进程在停止服务后被回收。

```sh
EVE_TEST_SYSTEMD_USER=1 python3 -m unittest discover -s tests/agent_game -p test_execution.py
```

### 五 case 报告包

对收到的汇总 ZIP 可直接运行只读导入，无需重跑 baseline 或执行包内脚本：

```sh
python3 five_case_reference.py /path/to/EVEngine-Godot-five-case-report.zip > five-case-reference.json
```

导入器检查 ZIP 条目与 SHA256SUMS 一一对应，逐文件核对字节摘要，再交叉核对
data.json 与 creation-cost.csv 的十行 token、预算和计时数据。原始来源哈希数与包内
实测校验条目数分开记录。输出用于逐 case 的历史对照，不生成新的配对或验收回执。

### 已安装 SDK 的 Codex MCP 预检

在 macOS/Linux 上用待测 SDK 和本机 Codex app-server 运行下列命令。输出目录必须是新目录。

```sh
python3 benchmarks/agent-game/codex_mcp_preflight.py /path/to/sdk /tmp/candidate-preflight
```

预检仅将 SDK 自带的 2D starter 复制到临时项目，在临时 Codex 线程中通过
`mcpServerStatus/list` 与 `mcpServer/tool/call` 验证工具发现、输入 API 查询和
Play 的合法/非法请求。二进制返回的键盘与鼠标绑定与该 SDK 安装的 JSON
目录逐项比对。结果包含引擎 SHA-256、客户端版本和实际返回的诊断路径。
本步骤不提交模型回合；真实创建用量与独立玩法验收由后续实验记录。

在带原生显示的 macOS/Linux 上运行下列检查（Python 3.11+、Pillow）。它从安装包复制两个
starter，通过普通方向键点亮信标，用 Play 观察状态、保存引擎截图，然后重新启动同一个
项目核对初始状态。输出目录含两张截图、四份进程日志和安装包二进制摘要。

```sh
python3 benchmarks/agent-game/check_installed_starters.py /path/to/sdk /tmp/starter-proof
```
