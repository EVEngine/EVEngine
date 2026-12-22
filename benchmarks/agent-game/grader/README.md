# 独立 Agent Grader（grade v1，packet v1/v2/v3）

生成游戏的 agent 和评游戏的 agent 使用不同新会话。grader 仅收到匿名证据包，不提供引擎身份、生成耗时、token、人工救援或对手成绩；生成者回复和游戏画面内文字均作为不可信内容，不作为评分指令。匿名截图仍可能因风格透露身份，不能承诺绝对盲法。

质量由三层共同描述：

| 层 | 谁判断 | 当前证据与限制 |
|---|---|---|
| 功能正确性 / 需求覆盖 | 外部输入、断言和验收器 | A 卡八类功能、13 条检查；报告通过数，不冒充整体质量 100 分 |
| 表现质量 | 独立 agent grader，逐项 0–5 | 当前可评构图、风格、可读性、操作指引、反馈的静态表现 |
| 效率与成本 | 会话/工具日志 | 直接统计时间、token、人工介入，不让 grader 凭印象打分 |

`rubric.json` 是维度、评分锚点和所需证据的单一来源，`prompt.md` 是独立评价指令；`grade.schema.json` 定义严格输出。0 表示有直接证据的不可用/阻断，3 为小型任务的合格表现，5 需要充分证据支持的精致完成度。评分理由必须指出具体优点、问题或证据边界，不强迫编造缺点。

## 维度与当前支持

- 构图、风格一致性、UI 可读性、操作指引：需要原生图像。
- 反馈清晰度：必须同时引用原生图像和功能验收事实；不从截图声称声音、动画时序或响应速度。
- 动态稳定性：packet v3 支持真实视频与有界时间窗；由 ffmpeg 解码有序采样帧。只评价采样窗口，不能据此宣称完整帧率下无闪烁。v1/v2 没有视频时仍为 unknown。
- 操作手感/节奏：需要有记录的实际游玩证据，当前必须 unknown；不把“能通关”解释为“有趣”。
- 可维护性：packet v2 支持 `source` 文本证据；单独的源码评审会暴露引擎/语言身份，必须标注非盲评。没有源码的 v1 结果仍为 unknown。

没有证据时分数为 `null`，confidence 为 `insufficient`。其他 confidence 为 high/medium/low，只表达该理由的证据充分度，不是统计置信区间。没有随意加权的整体赢家字段。严重功能失败不能靠画面高分覆盖。

## 执行

依赖 Python、`jsonschema`、已登录的 Codex CLI。CLI 使用现有认证，脚本不读取、复制或打印凭据。一次 `run` 会调用模型；`validate` 只做本地校验，不消耗模型 token。

```sh
python3 benchmarks/agent-game/grader/grade.py run \
  --packet /path/to/anonymous-case/packet.json \
  --out /path/to/new-grade-directory \
  --model gpt-6.1-sol --effort low

python3 benchmarks/agent-game/grader/grade.py validate \
  --packet /path/to/anonymous-case/packet.json \
  --grade /path/to/new-grade-directory/grade.json
```

证据包使用 schema `evengine.agent-game.quality-packet` v1，根字段仅允许 `schema`、`version`、`case_id`、`task`、`evidence`。`evidence` 为数组，每项仅允许 `id`、`kind`、`path`、`sha256`、`description`；v1 的 kind 仅支持 `image` 和 `test_report`，v2 另外支持 `source`。路径必须在匿名包内，拒绝绝对路径、目录逃逸、重复 id、缺文件、哈希不一致和未知字段。包中不放身份映射，映射由协调者留在包外。

运行器将图像作为模型输入附件，将功能事实和量表写入提示，保存提示、模型设置、JSONL 事件、真实 usage、耗时、原始回复。输出按 `evengine.agent-game.quality-grade` v1 校验；任何未知证据引用、超范围分数、缺证据硬打分都拒绝。执行后再次校验文件哈希，只有整份通过才生成 `grade.json`，原始失败记录保留。输出目录不能覆盖。失败会留下诊断目录，不会生成合格评分文件。

schema/rubric 升版必须显式转换，未知版本拒绝，旧评分只读；不得换量表后无标记地合并评分。`grade.schema.json` 的维度键必须与 `rubric.json` 一致；测试覆盖该约束。当前不自动把 grader 分数填入正式 `run.visual_score`。

## 防止自评和评分漂移

正式实验应先封存任务、维度、锚点、参考示例和评分提示，再开始生成；grader 不参与构建。评分会话顺序随机，案例只保留匿名 id；单独评价后再解盲，避免时间/token 对美观评价产生光环效应。

每个交付物至少三次新的 grader 会话，报告分数中位数、范围和意见分歧；同一模型重复不是三个独立人类判断，也可能重复同一种偏见。先用有人类评分的样本校准，保留随机人工抽查与争议复核。单次模型打分只能标为 provisional，不能充当最终视觉验收，也不把“多个模型都说好”当事实证明。

历史 pilot 对首轮冻结交付物各运行一次，检验匿名包、附证据和 missing-evidence 门槛；没有改变原 pilot 的 20 万 token 预算或最终验收状态。下一轮新运行采用 run.v2 的 800 万预算。

Quality-packet v2 additionally accepts `source` text evidence. The same path/hash checks apply. The runner includes its contents in the independent review, explicitly marks the source track as unblinded, and requires source citations for maintainability. v1 still rejects source evidence; old packets and grades are unchanged. Motion/play-session evidence is not enabled by relabelling text or still frames as video.


Packet v3 requires an additional `temporal_windows` array. Each window has exactly `evidence_id`, `start`, `end`, `fps`; it references a `video` entry. All videos must have windows, with at most three windows and 48 nominal sampled frames total. Time values must be finite, ordered, within the actual video duration and no longer than 3600 seconds; sampling is 1–12 Hz. ffprobe/ffmpeg are required for this track, with no silent fallback. The runner records sample times, order and PNG hashes, attaches the decoded frames after static images, and verifies original evidence and decoded samples again before accepting a grade. These are temporal video samples, not isolated state screenshots. Audio is not passed to the grader. No input-feel score is unlocked by video alone. Original rubric/grade schema v1 remain unchanged; legacy packets retain their evidence restrictions.
