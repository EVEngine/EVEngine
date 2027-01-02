# 全仓代码质量逐项审查

## 范围与勾选规则

本记录跟踪 2026-12-01 的全仓整改，不替代 CMake 模块声明或源码契约。
模块身份与范围来自 `scripts/module_boundary_audit.py`，覆盖嵌套模块。
第三方和 external 子模块审查消费边界；源码修复须在其拥有仓库实施。

每项依次完成机械扫描、人工核对入口与状态 owner、确认重复验证和失败传播、
整改、适用的回归测试与构建验证后，才能勾选模块。机械扫描不等于完成。只读审查项可在核对源码和现有测试契约后关闭；有代码修改的项必须通过适用构建与运行验证。
规模和分支数只用来定位候选，不能据此删除必要检查。

## 全仓步骤

- [x] 枚举 Git 跟踪文件的全部代码目录。
- [x] 执行全部 203 个声明模块的边界机械扫描。
- [ ] 逐模块人工复核、整改与验证。
- [ ] 非模块代码逐目录人工复核、整改与验证。
- [ ] 所有改动完成适用构建、测试和最终 `make check`。

## 模块清单

- [ ] `cmdline`（L-1，`src/engine/cmdline`，21 文件）：已逐文件人工审查；未闭环：Android Gradle 拒绝后保留旧输出。分开修 ZIP 路径与稳定排序、服务器端口和流读取、MCP/Run 退出。
- [ ] `common`（L-1，`src/engine/common`）：已逐文件人工审查；ScriptProvider/ScriptModule、RuntimeRegistry 与 Observer 已通过第十一、十二批定向验证；未闭环：Result 抛异常时的状态保证、Capability 双索引事务与 listener 生命周期、其余细项见 common-review.md；JSON 完整字节键第十四批真实 VM 用例与源门禁已通过。
- [ ] `devtools`（L-1，`src/engine/devtools`）：109/109 文件人工全文审查；GameWorldContext 栈平衡、ActionGuide shot index 与 HDR stride 已修复并验证；未闭环：Recipe revision 提交、Console VM owner、DAP 断点原子替换与暂停代次、LSP 编码与文档事务，完整取证见 devtools-review.md。
- [x] `agent`（L0，`src/modules/agent`，15 文件）：逐文件人工审查；运行和回放统一回调异常处理，Balance 候选原子发布，推理单次解析 provider 并复用动作掩码。第21批 Windows SHARED、make check 及 15 项原生/脚本用例首次通过。
- [x] `asset`（L0，`src/modules/asset`，41 文件）：B37 PackageStore 与 Registry 定向复验 6/6 通过。B39 EVDEF 读写准入随 43/43 原生定向通过，B40 EVPACK 范围预读与写入准入随 31/31 通过。B42 EVA 写入容量与 manifest 解压前预算随 27/27 通过。B43 EVPACK 存储限额与解码容器容量随 49/49 原生定向通过，B43 整体源码门禁通过。
- [ ] `attributes`（L0，`src/modules/attributes`，12 文件）：已逐文件人工审查；脚本 VM owner、数值/索引范围、资源精确整数范围及事务候选监听器已整改。Windows SHARED 的 EVFoundation、RPG/Graphics 目标构建通过，11 个属性单元、1 个真实 VM 与 9 个资源事务组合用例通过（`attributes-lane-*.log`），绑定目录 156 项零未解析。路径与递归预算、Projection 剩余提交顺序和原生 modifier 失败路径仍待修。
- [x] `authority`（L0，`src/modules/authority`，2 文件）：已逐文件人工审查；第19批 SHARED 构建、源门禁和 12 项定向用例均通过。原生查询副本保持自身规则，Squirrel 规则与事件快照在变更、释放和 GC 后可读。
- [ ] `crowd`（L0，`src/modules/crowd`，29 文件）：已逐文件人工审查；未闭环：部分 native legacy mutation 缺少有限值/范围校验，现有 canonical batch admission 与 legacy 路径分叉；scheduler 工作阶段可同步重入若干无 guard 的 agent/field mutation。；flow field 过大网格和 resolvePenetration 坐标转换、parallel 局部分配 budget 汇总过晚、flow cache 反复扫描淘汰与过大 staging copy。
- [ ] `data`（L0，`src/modules/data`，14 文件）：已逐文件人工审查；未闭环：数据边界剩余分配与失败契约风险，持续保持 trimmed 自有 hash
- [x] `database`（L0，`src/modules/database`，2 文件）：已逐文件人工审查；第17、18批 SHARED 构建和源门禁通过。真实 SQLite 回归覆盖映射回调期间连接同址重建、统一标识符引用、Query 复用及既有事务失败重试。第29批示例实跑重新发现事务脚本绑定把 VM 当作脚本参数；改为绑定所属 VM，并通过 canonical ModuleManager 路径进行双 VM 零参数调用、失败提交保留事务、回滚及成功重试的真实脚本回归。SHARED 全量链接与相关23例一次通过，三国示例正式冒烟通过。
- [x] `definitions`（L0，`src/modules/definitions`，2 文件）：源码全读；脚本持有独立目录与枚举快照；恢复沿用正式 ID 和 schema 校验；按类型走 canonical 有序范围且观察者读到已提交 revision；第24批完整 SHARED 构建、Definitions/运行时/编辑器 20/20、最终 make check 通过。
- [ ] `economy`（L0，`src/modules/economy`，18 文件）：已逐文件人工审查；未闭环：消息重入、剩余算术及其它 market phase 事务待修
- [x] `effects`（L0，`src/modules/effects`，7 文件）：逐文件人工审查；脚本 live effect/payload 检查世代，事件快照持有值，step/dispel 保持幸存项身份并缩小暂存范围。第23批 Windows SHARED、22项本模块定向和重跑 make check 通过。
- [ ] `emergence`（L0，`src/modules/emergence`，12 文件）：已逐文件人工审查；未闭环：drain 回调重入、失败重试部分应用、cooldown 边界、替换候选一致性。
- [ ] `filesystem`（L0，`src/modules/filesystem`，21 文件）：已逐文件人工审查；未闭环：文件生命周期、copy/replace 与事务专项
- [x] `game_event`（L0，`src/modules/game_event`，2 文件）：逐文件人工审查。移动重绑游标，恢复保留游标和位置，脚本事件出口返回拥有快照，Settlement 走统一批追加。第25批 Windows SHARED、4项原生和脚本定向与 make check 通过。
- [x] `grid`（L0，`src/modules/grid`，4 文件）：4 文件已审查；有效 pitch、非有限坐标、整数范围与 isometric 溢出已修复，失败保持输出不变；grid.spec 4 个原生用例通过（2026-12-03）。
- [x] `growth`（L0，`src/modules/growth`）：逐文件审查并修复物种导入事务、日历步进、确定性身份、繁殖发布和脚本构造；B45–B47 Windows Debug SHARED、B47 Growth 17/17、联合 58/58、`make check` 通过。
- [ ] `ik`（L0，`src/modules/ik`，9 文件）：已逐文件人工审查；未闭环：非有限目标/参数、缓存和脚本生命周期继续待修
- [ ] `inventory`（L0，`src/modules/inventory`，19 文件）：已逐文件人工审查；未闭环：分别做 native ID 耗尽、保存会话 owner、Bag/Equipment 转移候选和容器全元数据冲突。覆盖回调重入。
- [x] `logistics`（L0，`src/modules/logistics`，3 文件）：源码全读；clear兑现配方清除合同，活动配方替换保护已有缓冲和工序，产出容量避免有符号溢出，SoA在发布前预留所有列。第26批完整SHARED、logistics 7/7、make check通过。
- [ ] `math`（L0，`src/modules/math`，现 13 文件）：已逐文件人工审查。向量模长、距离和归一化共享 double 中间值；Voronoi/Worley/Gabor 共用 lattice 邻域范围检查，四种二维距离共用采样遍历；RNG 无效参数不推进状态，支持宽有限区间与半开端点。四个相关翻译单元 MSVC 语法检查通过，原生回归待统一构建验证。未闭环：位置/半径极值和 raycast 阈值、脚本 Vec/Mat 工厂所有权、hash1 整数输入分布及序列兼容性。
- [x] `orders`（L0，`src/modules/orders`，2 文件）：B48 脚本命令/Payload 按队列内容代数解析，事件为拥有快照。原生事件批序号预检和 v1 事件链完整校验通过。SHARED 全构建、104/104 原生、源码门禁和 Commandery RTS 六秒冒烟通过。
- [x] `os`（L0，`src/modules/os`，2 文件）：源码全读；剪贴板单次读取消除预查询竞争，SDL生命周期与空剪贴板/真实剪贴板原生回归通过；第十批 Windows SHARED 构建及 make check 通过。
- [ ] `pixelworld`（L0，`src/modules/pixelworld`，15 文件）：已逐文件人工审查；未闭环：15/15：Catalog 空状态与 fingerprint、runtime N²、codec coercion、生成坐标/工作预算、world GC、phase tick原子性、thermal summary、持久坐标和版本/端序
- [x] `platform_event`（L0，`src/modules/platform_event`，7 文件）：逐文件人工审查；复用 poll/wait 消费通知，真实 SDL 与队列消息恰好通知一次。第20批 Windows SHARED、make check 和原生用例通过。
- [x] `plugins`（L0，`src/modules/plugins`，2 文件）：源码审查完成；load/reload 同一 install 实现，失败回滚注册，原生代码驻留是避免 VM 悬空的必要生命周期措施；保持原实现。 本项未修改代码，不声称执行运行测试。
- [x] `policyregistry`（L0，`src/modules/policyregistry`，2 文件）：源码全读；脚本独立注册表和枚举由 VM 持有；按已有 v1 操作名复原重插，恢复共用 metadata 校验；有序范围查询，观察者读取已提交 revision。第25批完整 SHARED 构建、模块及组合 11/11、make check 通过。
- [ ] `production`（L0，`src/modules/production`，6 文件）：已逐文件人工审查；未闭环：revision、事件句柄、持久整数和周期 receipt
- [x] `profiler`（L0，`src/modules/profiler`，3 文件）：全文件人工审查；数值序列化、GPU provider 撤销/替换与跨帧借用已修复；profiler 定向回归与 Windows SHARED 构建通过。（2026-12-03）
- [ ] `property_access`（L0，`src/modules/property_access`，4 文件）：已逐文件人工审查；未闭环：窄化、嵌套有限值、容器写入事务及 Runtime lifetime。
- [x] `roster`（L0，`src/modules/roster`，3 文件）：3 文件已审查；回退环、pending 预算预留、历史计数及请求 ID 已修复；被删除策略仍有 pending 时禁止同名重建，旧请求结算不改变新策略；9 个原生用例通过（2026-12-03）。
- [ ] `schema`（L0，`src/modules/schema`，6 文件）：已逐文件人工审查；未闭环：反射/环第七批已修待测；仍有可变 shared alias、JSON 转义、重入和范围问题
- [x] `settlement`（L0，`src/modules/settlement`，11 文件）：逐文件人工审查。第24批验证批发布失败保留资源、日志和游标。第25批回放读取一次并检查错误类型，条件复用词法解析值，修复后10项定向通过。B45 条件数值与摘要去除区域设置依赖；普通事件保留 v1，全宽 tick 和随机决定序号用 v2，旧回放先验摘要再迁移。全 SHARED 构建、定向复验 59/59 和最终源码门禁通过。
- [x] `social`（L0，`src/modules/social`，3 文件）：逐文件人工审查完成，已确认问题修复及对应验证完成。test-batch4-0.log (six native social cases and script bindings)
- [x] `spatial`（L0，`src/modules/spatial`，14 文件）：人工审查闭环；B46 四树根外查询、两哈希检查/候选发布、六个 VM 拥有工厂及 SDK 元数据；Windows SHARED、66/66 定向与最终源门禁通过。
- [x] `statepatch`（L0，`src/modules/statepatch`，4 文件）：B31 StatePatch/Transaction 定向 8/8 通过，覆盖脚本拥有快照、序列耗尽和结构冲突。B35 精确 Int64 累加与双边溢出整批回退通过。B43 双精度往返及整数旧规范等价随 49/49 原生定向首过。B44 先登记适配器所有权，再发布两路监听。统一注销覆盖回滚、显式释放和析构，透明键查找消除回滚临时字符串分配。SHARED 全构建、定向复验 67/67 和源码门禁通过。
- [x] `tags`（L0，`src/modules/tags`，8 文件）：逐文件人工审查完成，已确认问题修复及对应验证完成。test-batch4-0.log (five native tags cases and script bindings)
- [x] `thread`（L0，`src/modules/thread`，12 文件）：逐文件人工审查；主线程投递绑定 Event 提供者代次，明确退役与入队合同；脚本新建对象和任务由 VM 释放。B10 JobSystem、B48 Windows SHARED 104/104 原生及最终源门禁通过；缺 Event 的 OBJECT profile 提供 L1/L2 模块及符号证据与 64 agent、4 worker 实际运行证据。
- [x] `timer`（L0，`src/modules/timer`，2 文件）：已逐文件人工审查；第10批 SHARED 重试构建及 Timer 定向 8/8 通过，覆盖 SDL 入场失败、provider 保留与重试、SDL 引用配对及 legacy step。
- [x] `towerdefense`（L0，`src/modules/towerdefense`，2 文件）：全文件人工审查；波次状态恢复先验证后发布，溢出边界修复，3 个专项回归通过。 本轮 SHARED 全目标构建通过（2026-12-03 Sol 批次1–4）。
- [ ] `transaction`（L0，`src/modules/transaction`，8 文件）：已逐文件人工审查；未闭环：撤销/恢复、可重入和批量失败合同
- [ ] `action`（L1，`src/modules/action`，48 文件）：已逐文件人工审查；未闭环：独立解决 notify handler 回调期 owner、Enter 后晚失败 tracking、能力资产完整 roundtrip、预览组合空成功。
- [ ] `asset_import`（L1，`src/modules/asset/import`，49 文件）：已逐文件人工审查；未闭环：Vegetation world transform reads malformed native mesh before admission; negative mesh mask index, UV int conversion, malformed normal basis and scene enum narrowing.；Structured source candidate budgets/identity, SCAD detached compilation boundaries and LDraw mirror contract; canonical Terrain seed and aggregate payload.
- [x] `crowd_thread`（L1，`src/modules/crowd/thread`，2 文件）：人工审查完成：weak owner 在 dispatch 内锁定；逐 partition 捕获用于弥补 join 不传播子任务失败；保持必要检查。核对停止、过期和失败回滚测试源码；本项无代码修改。
- [x] `dnut_interpreter`（L1，`src/modules/dnut_interpreter`，14 文件）：人工审查闭环；B47 词汇表与命令回调自注销、v2/v3 恢复候选、同 ID 故事隔离；Windows SHARED、58/58 定向（Dnut 20 项）及最终源门禁通过。
- [ ] `editing`（L1，`src/modules/editing`，32 文件）：已逐文件人工审查；未闭环：先修单新节点重复 pin；另分 task staging/progress、extension transition、history/codec 发布。
- [x] `i18n`：全文审查完成；统一格式化与参数解析、VFS 资源回收、locale 缓存世代和失败重试、VM 栈恢复、嵌入 NUL 的完整键与值；第十四批 Windows SHARED 构建、4 项 i18n 原生/脚本用例和 make check 通过。
- [ ] `image`（L1，`src/modules/image`，10 文件）：已逐文件人工审查；未闭环：有界像素尺寸与 owner、paste clipping/重叠/对齐、UV wrap重复写、rotate预算、decoder/encode候选cleanup
- [x] `joystick`（L1，`src/modules/joystick`，9 文件）：已逐文件人工审查；第15批 SHARED 构建与 make check 通过，Joystick 原生 5 项与脚本绑定均通过，覆盖真实 SDL 虚拟设备热插拔和保留的脚本 Pad。
- [ ] `network`（L1，`src/modules/network`，27 文件）：已逐文件人工审查；未闭环：UDP 队列重入、连接归属与发送模式序号；TCP 线程／NetRpc 生命周期、HTTP 容量及释放、Channel 复制和长度。
- [ ] `npc_ai`（L1，`src/modules/npc_ai`，13 文件）：已逐文件人工审查；未闭环：provider 替换未 stop、task key 碰撞、tick 部分成功重试、SmartObject owner、noexcept 分配、Decision 范围与 JSON、Squirrel handle owner
- [ ] `pixelworld_replay`（L1，`src/modules/pixelworld/replay`，2 文件）：已逐文件人工审查；未闭环：统一 runtime/incoming budget，再对 PixelWorld owner 的一个 tick 做可回滚发布或全量预检。
- [x] `pixelworld_streaming`（L1，`src/modules/pixelworld/streaming`，4 文件）：全文件人工审查；归档数字、分段容量与部分应用 ACK 修复，2 个组合回归通过。 本轮 SHARED 全目标构建通过（2026-12-03 Sol 批次1–4）。
- [x] `pixelworld_thread`（L1，`src/modules/pixelworld/thread`，2 文件）：源码全读；有界分区、单次回调、最早索引错误及原 scheduler 退役检测已修；parallel/retired-owner 定向、完整消费者重编、Graphics frame arena 与 make check 通过。
- [ ] `rpg`（L1，`src/modules/rpg`，94 文件）：已逐文件人工审查；未闭环：Fix actor/party save migration and prepared lifecycle；Reject malformed ProductControl field without Debug abort
- [x] `rx`（L1，`src/modules/rx`，2 文件）：全文件人工审查；订阅 RAII、VM 隔离、回调释放与派生上游 ownership 修复，native/script/GC 定向回归通过。 本轮 SHARED 全目标构建通过（2026-12-03 Sol 批次1–4）。
- [ ] `scene`（L1，`src/modules/scene`，36 文件）：机械扫描完成；人工审查待执行。
- [x] `sensing`（L1，`src/modules/sensing`，18 文件）：B41 Windows SHARED、76/76 定向测试与源码门禁通过。覆盖快照迁移、脚本候选所有权与重入、几何范围、preset 同名替换与计数策略、Environment 单定义快照。
- [ ] `sound`（L1，`src/modules/sound`，8 文件）：已逐文件人工审查；未闭环：部分解码错误投影、浏览器同步抛错、PCM 借用及窄化。
- [ ] `window`（L1，`src/modules/window`，6 文件）：已逐文件人工审查；未闭环：创建和多窗口事件修复，跨后端行为待验证
- [x] `action_game_event`（L2，`src/modules/action/game_event`，2 文件）：全部源码已核对并完成内部简化；保留 resolver/目标索引/序列化边界检查。Windows SHARED 编译与 actionGameEvent 回归通过（含重复启停不重复分发）。
- [x] `action_input`（L2，`src/modules/action/input`，6 文件）：逐文件人工审查及确认问题修复完成；第九批 Windows SHARED 全目标构建和 25/25 定向测试通过。
- [x] `asset_scene`（L2，`src/modules/asset/scene`，2 文件）：全文件人工审查；层级构建与索引收敛，循环、深树和顺序回归 3/3 通过。 本轮 SHARED 全目标构建通过（2026-12-03 Sol 批次1–4）。
- [ ] `audio`（L2，`src/modules/audio`，20 文件）：已逐文件人工审查；未闭环：Source/Scene/Audio OpenAL owner retirement and VM/source data ownership；Decode worker scheduling, decoder EOF/starvation and stale seek PCM
- [ ] `audio_editing`（L2，`src/modules/audio/editing`，16 文件）：已逐文件人工审查；未闭环：依次做源属性整数与 float 边界、效果链 owner 和上界、Transport 观察、Waveform loop budget。
- [ ] `combat`（L2，`src/modules/combat`，38 文件）：已逐文件人工审查；未闭环：CombatLoop occupies tick before successful admission and can publish locomotion/melee/damage before downstream failure; CombatCharacter callbacks, CombatAttributes finite-sum and damage reaction similarly need checked atomicity.；Melee samples endpoints only and discretizes vertical capsules, hit-memory key lacks attacker and pose failure halfway leaves prior sampled state committed. Window/pose providers need explicit lifetime and overlapping arm semantics.
- [ ] `crowd_editing`（L2，`src/modules/crowd/editing`，3 文件）：已逐文件人工审查；未闭环：运行时原子替换仍待与 Crowd owner 协调
- [x] `definitions_editing`（L2，`src/modules/definitions/editing`，5 文件）：源码全读；form持有不可变schema快照并以lifetime witness检测document退役/同地址重建；editor.definition 5/5原生用例、完整SHARED构建、第十二批make check通过。
- [x] `font`（L2，`src/modules/font`，5 文件）：逐文件人工审查完成；合并脚本释放和 FreeType face 构造清理，拒绝非法字号、资源类型、UTF-8，Windows SHARED 定向 `font.` 7/7 通过。
- [x] `input_editing`（L2，`src/modules/editor/input/editing`，2 文件）：全文件人工审查；数值与整数范围统一、容量限制和失败原子性整改，editor.input_map 定向回归通过。 Windows SHARED 全构建通过（2026-12-03 Sol 批次1–4）。
- [x] `keyboard`（L2，`src/modules/keyboard`，6 文件）：逐文件人工审查。统一单键查询，检查 IME 矩形并保护新的事件 owner。第25批 Windows SHARED、7项 `keyboard.*` 与 make check 通过，含矩形失败与 owner 交替。
- [x] `material_editing`（L2，`src/modules/graphics/material/editing`，8 文件）：全文审查。同步和异步任务使用 Material 服务自己的身份，记录队列局部 ID 与失效观察，两种销毁顺序均有回归。第 40 批 Windows Debug SHARED 全量构建、31 个定向用例和源码门禁通过。
- [x] `mouse`（L2，`src/modules/mouse`，9 文件）：人工审查闭环；B45 原生 RGBA8 光标所有权、复位及错误入口通过，Windows SHARED、59/59 定向、最终源门禁通过。Image 双配置隔离消费对象编译及符号证据为 L1，不包含裁剪客户端运行。
- [x] `network_editing`（L2，`src/modules/network/editing`，3 文件）：全部源码已核对；派生速率统一由模型计算，首样本和重置不再信任输入速率。Windows SHARED 编译与 2 个 telemetry 回归通过。
- [x] `npc_ai_editing`（L2，`src/modules/npc_ai/editing`，3 文件）：3 文件已读；入口与 pin/schema 校验完成，递归改为显式栈并保持诊断/指令顺序；4 个原生回归通过，含 16,000 节点长链和尾部环。
- [x] `physics_backend`（L2，`src/modules/physics/backend`，52 文件）：逐文件人工审查。第22批30项定向覆盖 accelerator 注册和 Box3D/Jolt 查询。第25批 Windows SHARED 和 make check 通过，共享恢复回归验证零步正时长被拒、完成零时长步可恢复。
- [x] `profiler_editing`（L2，`src/modules/profiler/editing`，2 文件）：逐文件人工审查及确认问题修复完成；第八批 Windows SHARED 全目标构建和相关原生定向测试通过（15/15）。
- [x] `queue_editing`（L2，`src/modules/editor/queue/editing`，2 文件）：全部 2 文件及 orders/production 快照测试已核对；临时借用复制为 owning snapshot，诊断检查面向可观察队列状态而非无效兜底；未修改、未运行测试。
- [x] `rpg_balance`（L2，`src/modules/rpg/balance`，5 文件）：全文件人工审查；trace 投影与首轮 seed 元数据一致性修复，rpg.balance 定向回归通过。 Windows SHARED 全构建通过（2026-12-03 Sol 批次1–4）。
- [ ] `scene_editing`（L2，`src/modules/scene/editing`，15 文件）：已逐文件人工审查；未闭环：先拒绝陈旧 host candidate，再修 回调后的 property provider identity/诊断。合并 restore 重复候选并验证重复 area。
- [x] `social_editing`（L2，`src/modules/social/editing`，3 文件）：源码全读；计划、直接操作和恢复复用运行时边身份，所有者和控制者单席位且失败时保留 revision；已有原子运行图发布。第26批完整SHARED、editor.social 3/3、make check通过。
- [x] `touch`（L2，`src/modules/touch`，6 文件）：6 文件已读；合并坐标转换、修复 64 位 ID 诊断及 owner 销毁顺序，明确仅最新实例接收事件；3 个原生回归通过，含实际 SDL 窗口坐标/delta/up 和双向销毁顺序。macOS 既有不缩放分支未实机验证。
- [ ] `graphics`（L3，`src/modules/graphics`，350 文件）：机械扫描完成；人工审查待执行。
- [x] `physics_softbody`（L3，`src/modules/physics/softbody`，7 文件）：已逐文件人工审查；第17批 SHARED 构建、源门禁及定向用例通过。已验证公开 legacy 数值入口、模型窄化、checked step 和已有运行时构建。
- [ ] `animation`（L4，`src/modules/animation`，117 文件）：已逐文件人工审查；未闭环：Clip registry reload multiple instances, scheduler numeric bounds, script construction/ownership, graph/mixer cycles and bones/topology generations require repair.；Spine load transaction/lifetimes; dynamic-bone terminal topology and FootIK contact contracts; montage candidate publication and callback reentrancy.
- [ ] `archspace`（L4，`src/modules/archspace`，13 文件）：已逐文件人工审查；未闭环：空间输入有限值与关系所有权仍待处理
- [ ] `asset_graphics`（L4，`src/modules/asset/graphics`，27 文件）：已逐文件人工审查；未闭环：先准备 mesh metadata 再上传并立即保护资源；独立处理 vegetation 顺序、atlas 溢出、材料 schema 和 ECS/backend 双向寿命。
- [ ] `building`（L4，`src/modules/building`，40 文件）：已逐文件人工审查；未闭环：Ghost/session/World 与 Map TileLayer 借用生命周期，借用 getGhost 可 delete-this，原生 session destructor 泄漏。；Canonical checked geometry/extent、pattern/placement 输入/assembly wire 与 hierarchy 代际。
- [ ] `buildingfx`（L4，`src/modules/building/fx`，3 文件）：已逐文件人工审查；未闭环：候选/输入和跨 owner 绑定边界仍有问题
- [ ] `camera`（L4，`src/modules/camera`，8 文件）：已逐文件人工审查；未闭环：先保护持久 camera 与 PlatformEvent owner；再修 PCG 捕获失败、CinemaDirector 恢复及资产 wire 浮点/转义。
- [ ] `card`（L4，`src/modules/card`，21 文件）：已逐文件人工审查；未闭环：手牌消费和健康唯一 owner，generation/reentry，restore 事务，脚本借用和重复扫描。
- [ ] `daynight`（L4，`src/modules/daynight`，22 文件）：已逐文件人工审查；未闭环：注入时钟、firefly ECS 释放、Pcg sink lifetime
- [ ] `decal`（L4，`src/modules/decal`，8 文件）：已逐文件人工审查；未闭环：确认 callback/capability/纹理真实 Graphics owner。另做 VFX alpha/timing 及 CPU bake 缓冲。
- [ ] `demo`（L4，`src/modules/demo`，2 文件）：已逐文件人工审查；未闭环：native SoundData ownership/Graphics Texture borrow documentation; script-owned SoundData requires compatible Audio Source lifetime and coverage for temporary input.
- [ ] `gpgpu`（L4，`src/modules/gpgpu`，26 文件）：已逐文件人工审查；未闭环：GPU 生命周期和 backends 失败后发布专项
- [ ] `graphics_editing`（L4，`src/modules/graphics/editing`，7 文件）：已逐文件人工审查；未闭环：先统一 primitive/vegetation 数字和 render 范围；另做 canvas pool 生命周期、budget 与重入。
- [x] `graphics_fog`（L4，`src/modules/graphics/fog`，21 文件）：逐文件审查并修复构造和浓度所有权、配置发布、固定步进、缓存键及 froxel 重复投影；B48 Windows Debug SHARED、定向 104/104、realtime-fog 6 秒冒烟和源码门禁通过。
- [ ] `graphics_raytracing`（L4，`src/modules/graphics/raytracing`，6 文件）：已逐文件人工审查；未闭环：Legacy reflection owner, SBT readiness/alignment, and output image fence lifecycle；Path cross-provider transaction and device SSBO/dispatch limits
- [ ] `hexmap`（L4，`src/modules/hexmap`，36 文件）：已逐文件人工审查；未闭环：第六批已修 bake 范围和 sphere brush。后续分 adoptGrid/units 原子性、视野足迹、scratch/erosion、mesh retry、边连接与共用几何。
- [ ] `map`（L4，`src/modules/map`，29 文件）：已逐文件人工审查；未闭环：TileLayer resize/script config/RPG Maker import overflow, partial publication, failed candidates retained in ECS; Map holds loaded layer raw pointers and inconsistent layer count. Tile custom data getter creates records.；Collision notifications can reuse invalidated layer/geometry during synchronous reentry and repeatedly retain all retired script adapters; artifact publication allows parallel staged duplicate handles.
- [x] `map_editing`（L4，`src/modules/map/editing`，6 文件）：锁定层原子恢复、预览数值、发布重入与导入原子性已验证。第23 Windows SHARED 9/9，minimal/OBJECT 关闭 Map 的 `EVMap_editing` 目标编译与符号检查通过（L1 和符号证据）。
- [x] `material_graphics_editing`（L4，`src/modules/graphics/material/graphics_editing`，1 文件）：源码全读；资源解析成功但空指针和 PBR 候选失败均在发布前拒绝，旧材质及文档修订保持；材质定向原生回归、Windows SHARED 构建与 make check 通过。
- [ ] `model3d`（L4，`src/modules/model3d`，11 文件）：已逐文件人工审查；未闭环：材质／脚本资源 ownership、批量构建部分失败、文件 RAII 和几何窄化。
- [ ] `physics`（L4，`src/modules/physics`，153 文件）：机械扫描完成；人工审查待执行。
- [x] `physics_bake_graphics`（L4，`src/modules/physics/bake_graphics`，8 文件）：已逐文件人工审查；第17批 8 项 Native/Squirrel 展示及实际 Graphics owner 更换用例均通过。范围内入口从现存已冻结播放器资产构造展示，未发现另需处理的 moved-from 或有效 Canvas 失败路径。
- [x] `physics_softbody_cook`（L4，`src/modules/physics/softbody/cook`，2 文件）：源码审查完成；recipe、网格索引及输出模型校验分属不同契约；只发布局部完成模型，保持原实现。 本项未修改代码，不声称执行运行测试。
- [ ] `physics_softbody_graphics`（L4，`src/modules/physics/softbody/graphics`，2 文件）：已逐文件人工审查；未闭环：Graphics mesh owner 跨替换仍未有身份检查。
- [x] `pixelworld_graphics`（L4，`src/modules/pixelworld/graphics`，2 文件）：逐文件人工审查及确认问题修复完成；第八批 Windows SHARED 全目标构建和相关原生定向测试通过（15/15）。 pixelworld 示例真实运行6秒通过；WebGPU未运行。
- [ ] `spritestack`（L4，`src/modules/spritestack`，5 文件）：已逐文件人工审查；未闭环：先以三轴闭合和极限投影测 sphere bottom cap。再处理 Graphics/texture 生命周期和 atlas 原子性。
- [ ] `stylize`（L4，`src/modules/stylize`，108 文件）：既有 Lane 2 证据含 79 个可读源码及 29 个嵌入 SPIR-V。CPU 图像候选统一 RAII，渲染队列任何退出均清除本次命令借用，LOD 只排序有限且有资格的候选，避免 NaN 破坏排序前提。独立 MSVC LOD 探针覆盖 120 个排列，旧实现有 12 个排序错误，新实现全部通过（`build/quality-audit/stylize-lod-probe/`）。原生回归覆盖无效命令后即刻重试及非有限距离的预算排序。尚待闭环：AttackVfx provider 身份与分阶段失败、StyleRecipe 发布和 Graphics/VM 资源寿命、粒子与残影的大步进预算、跨后端 shader 一致性及通用 batch sink 失败收尾。既有取证见 `lane-2-report.md` 的 Stylize 章节。
- [ ] `ui`（L4，`src/modules/ui`，83 文件）：机械扫描完成；人工审查待执行。
- [ ] `weapon`（L4，`src/modules/weapon`，29 文件）：已逐文件人工审查；未闭环：Projectile/Carrier handle reuse after resize；Motion finite/antiparallel cases and pool staging
- [ ] `animation_editing`（L5，`src/modules/animation/editing`，16 文件）：已逐文件人工审查；未闭环：skeleton ancestor/clip 时间线、数值和 graph pin/schema、多个 projection 一致性。
- [x] `archspace_editing`：全文审查；快照类型、整数掩码与共同预算统一准入，按规范域默认值重置，失败保持旧文档；第21批 Windows SHARED、make check 和对应原生回归通过。
- [x] `archspace_hd2d`（L5，`src/modules/archspace/hd2d`，2 文件）：已逐文件人工审查；第16批 SHARED 构建与定向 4/4 通过，非法尺寸及未知层均保留图层、网格和修订号。批次源码门禁待定。
- [x] `archspace_map`（L5，`src/modules/archspace/map`，2 文件）：全文审查完成。第22批将网格、坐标和图块边长准入前移，直接应用强类型方向并保留借用层。四项 ArchSpace 定向用例覆盖拒绝后旧投影完整保留及成功重试。
- [x] `asset_physics`（L5，`src/modules/asset/physics`，2 文件）：人工审查完成：包读取、definition 解码和 ClothModel 验证各承担不同边界；保持原实现。核对两条 asset.physics 集成用例源码；本项无代码修改，不声称执行原生测试。
- [x] `asset_stylize`（L5，`src/modules/asset/stylize`，4 文件）：源码审查完成；导入包与运行加载均是不可信入口，重复的格式约束不能直接删除；GPU 创建在 CPU 校验后，reload 以候选 swap 发布，保持原实现。 本项未修改代码，不声称执行运行测试。
- [ ] `avatar`（L5，`src/modules/avatar`，18 文件）：已逐文件人工审查；未闭环：Avatar owner/reentrant destroy and VM factory/retired objects；VRM real Graphics owner and candidate failures; legacy projection retirement
- [ ] `building_editing`（L5，`src/modules/building/editing`，7 文件）：已逐文件人工审查；未闭环：先统一旧实例 definition/move 候选。后续修 base revision、Drag owner 和 preview clone。
- [x] `camera_editing`（L5，`src/modules/camera/editing`，3 文件）：全文审查完成。明确相机借用及显式解绑的 owner-thread 契约，四项相机定向测试通过。
- [ ] `climbing`（L5，`src/modules/climbing`，34 文件）：已逐文件人工审查；未闭环：R；u
- [x] `combat_navigation`（L5，`src/modules/combat/navigation`，2 文件）：源码审查完成；create 校验不可变投影配置，steer 校验每次输入及整数投影范围，Path 为局部 unique_ptr；这些检查各有边界职责，保持原实现。 本项未修改代码，不声称执行运行测试。
- [x] `decal_editing`（L5，`src/modules/decal/editing`，4 文件）：逐文件人工审查；纹理解析回调重入写入时，样式与三路纹理仍来自同一份发布快照。第20批 Windows SHARED、make check 和原生用例通过。
- [ ] `fluids`（L5，`src/modules/fluids`，89 文件）：机械扫描完成；人工审查待执行。
- [ ] `gpuagents`（L5，`src/modules/gpuagents`，28 文件）：已逐文件人工审查；未闭环：Graphics worker/renderer ownership and staged failure；SurfaceField single-writer and stable phase ordering
- [ ] `hd2d`（L5，`src/modules/hd2d`，4 文件）：已逐文件人工审查；未闭环：Sprite ECS generation 和 Graphics retirement，另补 TileMap backend 失败证据。
- [x] `level_editing`（L5，`src/modules/map/level/editing`，12 文件）：逐文件审查并修复历史逆序、事务 apply/resize、Brush/Stamp 几何及 Level codec 读写契约；B41–B44 Windows Debug SHARED、B44 定向 67/67、`make check` 通过。
- [ ] `particles`（L5，`src/modules/particles`，39 文件）：已逐文件人工审查；未闭环：P；o
- [x] `physics_action`（L5，`src/modules/physics/action`，2 文件）：逐文件人工审查及确认问题修复完成；第八批 Windows SHARED 全目标构建和相关原生定向测试通过（15/15）。
- [ ] `physics_cloth`（L5，`src/modules/physics/cloth`，17 文件）：已逐文件人工审查；未闭环：GPU ping-pong／申请失效与 factory owner、CPU 哈希和容量、形状目标非有限、删除重复 topology 段。
- [ ] `physics_destruction`（L5，`src/modules/physics/destruction`，21 文件）：已逐文件人工审查；未闭环：lastTick和snapshot窄化、schema/数组预算、FractureRecipe种子、script factory无release hook、instance restore 与派生缓存生命周期
- [x] `physics_destruction_cook`：全文审查完成；Planar/Radial 共享切割和实际骨骼预算、Voronoi 共面退化面结构化失败；真实 360 索引退化几何回归及 13 项所属原生测试、第十四批 Windows SHARED 构建和 make check 通过。
- [x] `physics_destruction_dust`（L5，`src/modules/physics/destruction/fx`，4 文件）：完成逐文件审查。深度缓冲原子准备、投影范围与失败重试、atlas 目标及发布身份已修复。第15、16批 SHARED 构建和 make check 通过；dust 四项、同源身份及三项 Volumetric froxel 定向用例通过。
- [x] `physics_destruction_editing`（L5，`src/modules/physics/destruction/editing`，2 文件）：全部 2 文件及 fractureRecipeSchemaMirrorsDefaults 契约已核对；默认值取自 FractureRecipe，schema 构建职责独立，无冗余防御分支；未修改、未运行测试。
- [ ] `physics_destruction_graphics`（L5，`src/modules/physics/destruction/graphics`，6 文件）：已逐文件人工审查；未闭环：G；r
- [ ] `physics_editing`（L5，`src/modules/physics/editing`，7 文件）：已逐文件人工审查；未闭环：补现有整数 collider/joint 与 reject geometry 组合回归，后续修 target/World wrapper 生命周期。
- [x] `physics_rope`（L5，`src/modules/physics/rope`，9 文件）：源码全读；拓扑批修改、位置历史、粒子预算、有限跨度和零 dt 力保持已修；绳索及 CPU backend 定向回归、Windows SHARED 构建与 make check 通过。
- [x] `physics_softbody_editing`（L5，`src/modules/physics/softbody/editing`，2 文件）：全部 2 文件及 creationSchemaMatchesDefinitionDefaults 契约已核对；20 个属性以 SoftBody3DDefinition 为默认值来源，无运行态所有权或重复验证；未修改、未运行测试。
- [x] `physics_trajectory`（L5，`src/modules/physics/trajectory`，4 文件）：人工审查闭环；B41 换源与同 ID 定义重置、排除 ID 预验，B42 World3D 恢复代次失效；Windows SHARED、两批定向 76/76 与 27/27、源门禁通过。附件源保持调用方借用合同。
- [x] `pixelworld_physics`（L5，`src/modules/pixelworld/physics`，4 文件）：第27批 Windows SHARED 完整构建（5462 索引），tests-batch27.log 原生 7/7 首过，覆盖 INT_MIN/MAX halo、内部法向、terrain 失败保全和 fragment 越界转换。
- [ ] `procgen`（L5，`src/modules/procgen`，461 文件）：机械扫描完成；人工审查待执行。
- [ ] `rts`（L5，`src/modules/rts`，66 文件）：机械扫描完成；人工审查待执行。
- [x] `scene_physics`（L5，`src/modules/scene/physics`，2 文件）：全文件人工审查；typed ECS facade 的现有 owner/访问边界保留，无确认缺陷、无修改。未声称新增运行验证。（2026-12-03）
- [ ] `spritestack_editing`（L5，`src/modules/spritestack/editing`，3 文件）：已逐文件人工审查；未闭环：合法整数和 float 表示边界、resolver 空失败／重入、raw layer 与部分发布。
- [ ] `stylize_action`（L5，`src/modules/stylize/action`，6 文件）：已逐文件人工审查；未闭环：handle 范围时间推进需 AttackVfxRuntime owner 改造
- [x] `stylize_editing`（L5，`src/modules/stylize/editing`，5 文件）：已逐文件人工审查；第16批 SHARED 构建与 Stylize 定向 8/8 通过，复用 Graphics 资源生命周期，真实 Vulkan 同址重建后拒绝旧编译代并允许复编。批次源码门禁待定。
- [ ] `tactics`（L5，`src/modules/tactics`，28 文件）：已逐文件人工审查；未闭环：玩法推进先于授权；合法快照 cursor/side 与准备生命周期；RoundStart roster/charge 部分写；视线拓扑和边界；动作跨 battle membership；回放部分应用；多个解析入口的 Result 短路和非法脚本直建。
- [ ] `tensor`（L5，`src/modules/tensor`，35 文件）：机械扫描完成；人工审查待执行。
- [ ] `ui_editing`（L5，`src/modules/ui/editing`，10 文件）：已逐文件人工审查；未闭环：先修 theme 失败通道原子性及 layout 数字。随后验证 graph 深度、共享遍历、GPU/资源回调。
- [ ] `vehicle`（L5，`src/modules/vehicle`，24 文件）：已逐文件人工审查；未闭环：physics attach 和 factory 事务，damage 和 event reentry，属性／结算唯一 owner、订单重复投影。
- [ ] `virtualgeometry`（L5，`src/modules/virtualgeometry`，13 文件）：已逐文件人工审查；未闭环：第七批输入/容量已修；upload 生命周期、viewport、LOD 和 WebGPU 证据待补；GPU 固定 124 triangles 会遗漏合法大 cluster 或默认构建出的 parent 尾部
- [ ] `voxel`（L5，`src/modules/voxel`，14 文件）：已逐文件人工审查；未闭环：查现有 VoxelWorld 改动后的 chunk/visible batch 生命周期，单独处理坐标与 packed texture 兼容。
- [ ] `warship`（L5，`src/modules/warship`，7 文件）：已逐文件人工审查；未闭环：hull 跨实体 owner、GC／定义覆写、两种导入部分发布及数值边界。
- [ ] `agent_tensor`（L6，`src/modules/agent/tensor`，7 文件）：已逐文件人工审查；未闭环：运行时 tensor/shape 和 provider 边界待修
- [x] `animation_tensor`（L6，`src/modules/animation/tensor`，7 文件）：B47 旋转轨道独立发布保留位置、缩放和事件/同步标记。真实微型 ONNX 覆盖有效输出、错误形状/类型/非有限值及 auto 后备。构建、58/58 定向和源码门禁通过。
- [ ] `asset_procgen`（L6，`src/modules/asset/procgen`，20 文件）：已逐文件人工审查；未闭环：GPU callback 的 owner/rollback、实例 budget 和几何转换，剩余重复计划构造。
- [ ] `avatar_editing`（L6，`src/modules/avatar/editing`，5 文件）：已逐文件人工审查；未闭环：复合动态改动部分已修，剩余 owner/staging 待修
- [ ] `biome_editing`（L6，`src/modules/procgen/biome/editing`，5 文件）：已逐文件人工审查；未闭环：检查 region/runtime 单 revision owner，并验证命令注册失败 rollback。
- [ ] `dialogue`（L6，`src/modules/dialogue`，34 文件）：已逐文件人工审查；未闭环：池谓词和 runner 回调重入、VM roots、双 runtime 来源／导入索引、restore 事务、voice Source owner 与 localization 长度／有限值，遗留数值缩窄。
- [x] `dialogue_editing`：全文审查；结构化编译结果与内部类型化产物统一，直接索引 pin 并校验实际节点 schema；第21批完整构建、源门禁和四项对话回归通过。3d/OBJECT 禁用 dialogue 时独立编译通过，符号扫描无 ConversationDocument/RuntimeBuilder 引用（L1 与符号依赖证据）。
- [x] `domain_gizmo_editing`（L6，`src/modules/editor/gizmo/editing`，2 文件）：全文件人工审查；主计算失败时不创建次 Result，失败传播一致；editor.gizmo 定向组合回归与 Windows SHARED 构建通过。（2026-12-03）
- [ ] `editor`（L6，`src/modules/editor`，94 文件）：已逐文件人工审查；未闭环：Editor/Script owning factory VM GC、borrowed tools/brush dependencies、Editor-first command service 与 host lifecycle；shared factory null 实例及 projection 状态。；Document save ticket 元数据和 reentry、ImportCoordinator stale ticket 世代复活、AssetDB/sidecar atomic publication 与 thread/path contract。
- [ ] `fluids_editing`（L6，`src/modules/fluids/editing`，8 文件）：已逐文件人工审查；未闭环：候选/粒子配置问题局部已修，其余待补
- [x] `gpuagents_editing`（L6，`src/modules/gpuagents/editing`，2 文件）：第27批 Windows SHARED 完整构建（5462 索引），tests-batch27.log 2/2 首过；实际 SurfaceField 和 Life profile 保持同一非默认原点，backend 配置成功后发布候选。
- [x] `hd2d_editing`（L6，`src/modules/hd2d/editing`，3 文件）：全文审查。精灵保留作者选定帧，整数编辑拒绝分数并保留合法历史快照。第 39 批六个 provider-present 用例通过；冷 minimal Windows Debug OBJECT 的 provider-absent 聚焦组合已编译、链接并运行，文档编辑和预览继续工作，两个发布入口返回 Unsupported，符号与导入检查未发现运行时 provider 依赖（L1/L2 及该组合的可观察证据，`hd2d-trim-run-batch39.log`）。第 40 批源码门禁覆盖以上改动。
- [ ] `lighting_editing`（L6，`src/modules/graphics/lighting/editing`，7 文件）：已逐文件人工审查；未闭环：非法数值痕迹局部已修；适配器 publish 和跨平台证明未完
- [x] `localization_editing`（L6，`src/modules/i18n/editing`，3 文件）：B46 音源两种销毁顺序、同址重建和普通回调冲突通过。B47 同修订替换仍拒绝过期资产且保留当前播放，构建、58/58 定向和源码门禁通过。可选 provider 缺失有源码裁剪证据，未补独立平台运行证据。
- [x] `particles_editing`（L6，`src/modules/particles/editing`，4 文件）：全文审查完成。修复预算算术与链路准入，离屏预览服务复用编译结果，七项粒子定向测试通过。
- [ ] `particles_graphics_editing`（L6，`src/modules/particles/graphics_editing`，3 文件）：已逐文件人工审查；未闭环：发布与 GPU 生命周期未完
- [x] `pixelworld_editor`（L6，`src/modules/pixelworld/editor`，4 文件）：B31 Windows SHARED 全构建、5470 索引，tests-batch31.log PixelWorldEditor 8/8 首过。覆盖实际过滤/清空、旧回调按规则 ID、两个销毁顺序、延迟挂载、移动和同址 Table。B30 断言分项修正已通过；B31 独立 meadow 日志问题修复，统一源门禁 make-check-batch31-retry.log 已通过。
- [x] `procgen_animation`（L6，`src/modules/procgen/animation`，4 文件）：逐文件已审；按骨骼与 inverse-bind 统一重映射，Squirrel `copySkin` 持有独立 CPU 绑定。第 23 批 Windows SHARED 全目标、34 项定向原生及源门禁重试均通过。
- [ ] `procgen_editing`（L6，`src/modules/procgen/editing`，34 文件）：已逐文件人工审查；未闭环：R；o
- [x] `procgen_graphics_editing`（L6，`src/modules/procgen/graphics_editing`，2 文件）：第27批 Windows SHARED 及两项 heightmap 定向通过，覆盖运行态 Graphics provider 存在/缺席。第28批 3d OBJECT 显式关闭 Procgen、桥和关联消费者，链接通过（L2），已跑宿主 basic 三秒（L3）。配置与对象缺席见 procgen-trim-evidence-batch28.json；初次 86 个未解析符号涉及的独立模块边继续追踪。
- [ ] `procgen_physics`（L6，`src/modules/procgen/physics`，4 文件）：已逐文件人工审查；未闭环：World3D 仅释放底层 body/shape，caller-owned C++ wrappers 未释放；script Body3D 借用需要可失活 owner/lease，以免删除 wrappers 后悬空。
- [ ] `sceneloader`（L6，`src/modules/scene/loader`，4 文件）：已逐文件人工审查；未闭环：Graphics-owned Texture 直接 delete、异步 drain/Assimp 快照、scene/Pefab 生命周期和 reload 先删后建、tags/bounds/geometry diff
- [x] `sceneloader_editing`（L6，`src/modules/scene/loader/editing`，3 文件）：逐文件人工审查完成，已确认问题修复及对应验证完成。implementation review complete. No source changes or confirmed defects. Reviewed existing `editor.scene_import` composition case, no source-change-triggered check required.
- [x] `virtualgeometry_editing`（L6，`src/modules/virtualgeometry/editing`，3 文件）：全文件人工审查；合法整数输入、resolver 重入与失败不提交修复，4 个定向回归通过。 本轮 SHARED 全目标构建通过（2026-12-03 Sol 批次1–4）。
- [x] `voxel_editing`（L6，`src/modules/voxel/editing`，9 文件）：逐文件审查完成。目标双向销毁、快照原子验证、调色板类型、命令整型边界与有界射线均有原生回归。第40批 Windows SHARED 定向 31/31、source-quality gate 通过。minimal/OBJECT 关闭 voxel provider 后仅编译 Catalog 和 Commands，两对象 194 条未定义符号中无运行时 provider 引用（L1，未做裁剪宿主链接或运行）。
- [ ] `weather`（L6，`src/modules/weather`，15 文件）：已逐文件人工审查；未闭环：让 Weather::build 状态/GPU lease 一次发布并复用 Lightning retirement。后续处理时钟和雷击重触发。
- [ ] `action_editor`（L7，`src/modules/action/editor`，22 文件）：已逐文件人工审查；未闭环：ActionPreviewProfileStore can delete a valid sidecar during failed replacement; profile and skeleton validation also miss invalid shading/ambiguous normalized names.；Widget ruler generation can be unbounded, time math can overflow, and inspector/draw borrow invalidatable storage across callbacks. Drag and preview transactions need explicit stale/reentry protocol.
- [ ] `animation_editor`（L7，`src/modules/animation/editor`，21 文件）：已逐文件人工审查；未闭环：ControlRig 重复 compile，以及 clip import 历史和 preview/commit 结果合约、renderer getter O(N²)
- [ ] `archspace_editor`（L7，`src/modules/archspace/editor`，4 文件）：已逐文件人工审查；未闭环：补失效投影结束 capture 的现有回归，独立验证 command/factory 注册回滚。
- [ ] `audio_editor`（L7，`src/modules/audio/editor`，15 文件）：已逐文件人工审查；未闭环：transport/sink/attach 的部分更新失败和重复数据投影。
- [ ] `avatar_editor`（L7，`src/modules/avatar/editor`，6 文件）：已逐文件人工审查；未闭环：编辑 preview 身份与 runtime 投影边界待修
- [ ] `biome_editor`（L7，`src/modules/procgen/biome/editor`，6 文件）：已逐文件人工审查；未闭环：修文档成功但预览失败的结果。覆盖 undo/redo 选择、script seed parity、注册回滚。
- [x] `building_editor`（L7，`src/modules/building/editor`，3 文件）：源码全读；跨会话绑定 epoch 与拖动回调后复核，失败释放取消提交；Building 3/3、Editor API 7/7 原生回归、完整 Windows SHARED 构建及第十一批 make check 通过。
- [x] `dialogue_editor`（L7，`src/modules/dialogue/editor`，2 文件）：2 文件已审查；复用公共 UTF-8 工具，换行和时长按 code point 计数；2 个字幕预览回归通过。契约为有效 UTF-8/code point，并非字素簇（2026-12-03）。
- [ ] `fluids_editor`（L7，`src/modules/fluids/editor`，8 文件）：已逐文件人工审查；未闭环：编辑 preview/adapter/存储生命周期待修
- [x] `gpuagents_editor`（L7，`src/modules/gpuagents/editor`，5 文件）：全文件人工审查；预览 adapter 缺陷修复，editor.gpuagents_preview 组合回归与 Windows SHARED 构建通过；不据此宣称 GPU 跨后端等价。（2026-12-03）
- [x] `graphics_editor`（L7，`src/modules/graphics/editor`，5 文件）：全文件人工审查；ReflectionProbe 脚本返回值观察与失败传播修复，原生组合测试、全目标 SHARED 构建及 make check 通过。
- [x] `heightmap_target`（L7，`src/modules/procgen/heightmap_target`，4 文件）：逐文件人工审查及确认问题修复完成；第九批 Windows SHARED 全目标构建和 25/25 定向测试通过。 三个编辑器示例6秒启动通过；level-designer完整studio_smoke经真实MCP执行通过（雕刻、撤销重做、保存重载和试玩）。
- [x] `level_editor`（L7，`src/modules/map/level/editor`，现 3 文件）：全文件已审查；四类脚本工厂使用 release hook，buffer/target/session 共享实际 native owner；拒绝失败 rollback 后替换绑定；8 个 Level 用例及 10 个既有编辑器组合用例通过（2026-12-03）。原生借用 API 保持显式调用者生命周期契约。
- [ ] `material_editor`（L7，`src/modules/graphics/material/editor`，11 文件）：已逐文件人工审查；未闭环：Gesture 用起始 base revision 并报告冲突。后续验证有限相机、重复 selection 和注册回滚。
- [x] `physics_editor`（L7，`src/modules/physics/editor`，5 文件）：逐文件人工审查及确认问题修复完成；第九批 Windows SHARED 全目标构建和 25/25 定向测试通过。
- [ ] `procgen_editor`（L7，`src/modules/procgen/editor`，7 文件）：已逐文件人工审查；未闭环：free camera focus 已修，余 actor/candidate contract 待处理
- [ ] `scene_editor`（L7，`src/modules/scene/editor`，19 文件）：已逐文件人工审查；未闭环：分 Prefab 拓扑与 resolver 身份、placement pose 原子性、ScriptComponent generation/replay、evidence 共享索引。
- [x] `stylize_editor`（L7，`src/modules/stylize/editor`，2 文件）：2 文件及 offscreen_authoring_graphics_tests.cpp 的缺席后端契约已核对；nullable 后端检查必要，临时 candidate 避免修改源文档。未修改代码，未声称运行验证。
- [x] `tilelayer_target`（L7，`src/modules/map/tilelayer_target`，2 文件）：全文件人工审查；脚本 target ownership 与 ECS generation 修复，脚本组合及 stale source 回归通过。 本轮 SHARED 全目标构建通过（2026-12-03 Sol 批次1–4）。
- [ ] `ui_editor`（L7，`src/modules/ui/editor`，14 文件）：已逐文件人工审查；未闭环：主题删除/重做先提交后 preview 失败，活动主题 publish 一致性，offscreen owner 和 asset callback 视图 revision
- [ ] `voxel_editor`（L7，`src/modules/voxel/editor`，9 文件）：已逐文件人工审查；未闭环：修 delete/undo/redo 提交后失败与选中项，之后合并 socket tag/kind 和构造 rollback。
- [x] `voxelworld_target`（L7，`src/modules/voxel/voxelworld_target`，2 文件）：全文件人工审查；脚本 target ownership 与 world witness 修复，脚本组合及销毁顺序回归通过。 本轮 SHARED 全目标构建通过（2026-12-03 Sol 批次1–4）。

## 非模块目录

- [ ] src 非模块入口与构建配置：文件清点完成；人工审查待执行。
- [ ] cmake 与根 Makefile/CMakeLists.txt：文件清点完成；人工审查待执行。
- [ ] .github：文件清点完成；人工审查待执行。
- [ ] scripts：文件清点完成；人工审查待执行。
- [ ] test：文件清点完成；人工审查待执行。
- [ ] examples：文件清点完成；人工审查待执行。
- [ ] platform：文件清点完成；人工审查待执行。
- [ ] plugins：文件清点完成；人工审查待执行。
- [ ] tools：文件清点完成；人工审查待执行。
- [ ] benchmarks：文件清点完成；人工审查待执行。
- [ ] assets 中的代码：文件清点完成；人工审查待执行。
- [ ] docs 中的代码与示例：文件清点完成；人工审查待执行。
- [ ] external 与 third-party 消费边界：文件清点完成；人工审查待执行。

## 整改记录

### RTS 脚本绑定（进行中）

- 脚本注册已分离到 `src/modules/rts/RTSScriptBindings.cpp`。
- 12 处 Match 身份解析复用内部 `ResultRef<Match>` helper，保持错误诊断与同步借用。
- 121 个脚本方法名称和注册顺序一致。
- 新增回归覆盖非法身份、缺失对象、跨实例查询与正常配置。
- 全仓 make check 和 Windows Debug SHARED 构建通过；新增身份解析用例通过。
- RTS 其余文件待审查，模块不勾选。

### 已确认的内部简化（已编译，逐路径验证见末尾）

- Timer：SimulationClock 由构造函数建立且不重置，去掉 getter 的不可达空分支；Result 的布尔观察已消费检查责任，移除重复 ignore。
- ThreadPool：Task 在入队完成前由局部 unique_ptr 管理，避免队列分配抛出时泄漏。
- VirtualGeometry：ByteData 用局部 unique_ptr 管理，移除 throwing new 后不可达判空，读回失败或抛出时自动释放。
- Runtime：关闭时用 std::erase 一次清理所有本实例栈项，取代重复查找删除。
- scene_physics、statepatch、RTS、tactics：直接转交同类型 Result，去掉失败后原样重建 Result 的分支。

- ActionGameEventSink：复用 capability 注册/撤销的幂等保证，去掉额外 enabled 查询；log 由引用构造且从不重置，去掉不可达空分支。

### UI、命令行与工具（进行中）

- UI 脚本注册及栈参数适配分离到 UIScriptBindings.cpp；230 个注册相关表达式经去除格式空白对比保持一致。
- 58 个既有脚本参数基线项仅迁移文件路径，没有新增豁免。
- Cmdline handler 使用局部 unique_ptr，覆盖 setup/parse 抛异常时释放；新增异常回归通过。
- 素材管线 parser 去掉 fallback 后重复执行的三项提取；10 个 Python 测试通过。
- cmdline 尚待处理：Create 未检查写入失败；Build 输出目录与错误传播需审查；DevServer 部分发送/路径边界需审查。这些问题不作为已完成项。
- network_editing 已完成：派生速率统一由模型计算，首样本与计数器重置回归通过。
- os 已读源码；SDL timer 初始化/释放配对和剪贴板分配异常安全待核对。

### 命令行追加核对

- 21 个代码文件已逐文件读取；不是已整改完成。
- 合并 DevServer 两个平台完全重复的参数注册类；MCP 资源后缀检测使用 C++20 ends_with。
- Clean/Test 空实现不再返回假成功，回归用例要求非零状态和明确诊断。
- SDK 下载工作目录由单一局部 cleanup 管理，移除 13 处重复清理，避免清理覆盖原始 filesystem error；既有成功/校验失败/空响应集成测试待执行。
- 尚未关闭：SDK 安装 moveOrCopy 的原子性与声明契约不符；ZIP 读取/写入错误传播与路径边界；文件复制吞错；Create 写入检查；DevServer 部分发送；MCP 部分参数异常不在处理边界内。

### 验证批次

- Windows Debug / SHARED 全构建通过（7 个共享库、29 个测试域和 eve），新增 RTS/UI 绑定翻译单元均已编译。
- make check 通过（base=origin/dev），包括 Duration Result 转发改动；最新 Data/Roster 改动后的最终重跑也已通过。
- 28 个定向原生用例通过：cmdline.runArgs 3、cmdline.Register 1、cmdline.getAndroid 4、timer 4、thread.pool 12、RTS 新回归 1、actionGameEvent 1、network telemetry 2。
- 素材管线 Python 测试 10/10 通过；UI 绑定审计基线测试 9/9 通过。
- 新增全模块防御代码模式扫描报告 build/quality-audit/defensive-code-census.json（203 模块及 12 个非模块代码根，5809 个指定后缀代码文件；不涵盖着色器和其他语言，不能视为完整人工审查）。
- 新扫描确认 particles/weapon 的 Duration Result 可直接转交，已简化；所属模块的其余审查未完成。
- touch 事件转换合并同窗口尺寸查询、用内部引用消除必非空输出参数检查；已编译，坐标路径回归待补充验证。头文件的越界 NaN 描述与实际抛异常不一致仍未关闭。
- keyboard 全部源码已读；单键查询临时 vector 分配和输入法坐标转换边界待评估。
- profiler 已读源码；JSON 数值的 locale/截断问题、可选 GPU provider 缓存生命周期与热路径重试待处理。
- OBJECT 链接、其他平台构建和全套 CI 未执行，不作通过声明。

### 语义扫描与追加验证

- C++ 语义审计：当前 Windows 配置 1838 个编译单元全部完成，0 failed、0 missing；不是跨平台覆盖声明。源代码后续修改会使相应 finding 的 source hash 失效，须复核。
- 词法扫描覆盖 3851 个文件、1362 个候选；语义排序队列 1861 个候选。二者口径不同，均不能作为已确认缺陷数。报告保存在 build/quality-audit/。
- 长行扫描额外识别 23 个压缩实现文件，避免仅用行数漏掉复杂模块；camera/editing、decal/editing 等仍待逐函数审查。
- 追加原生用例通过：particles 时长 1、advancedCarrier 1、UI 可选参数 1、UI photo-mode seam 26、touch 基础 2、data 8、scene physics 2、tactics 脚本会话 1、VirtualGeometry GPU 读回 1。
- Data 压缩缓冲区改局部 unique_ptr，结果对象构造成功后转交，移除只覆盖特定异常的手工清理。core 已重新编译，8 个 data 用例通过。ByteData/CompressedData 拷贝赋值、DataView 借用、压缩输入尺寸仍未关闭。
- Roster 3 个文件已读：fallback 检查改为无副作用查找，并在注册时阻止整条链成环；新增链尾和三节点环回归已通过，Roster 共 5 个用例通过。预算与多个 pending request 的关系仍需核对，模块不勾选。
- property_access 4 个文件已读：统一校验和 observer snapshot 必须保留；脚本数组/表写入可能先改部分状态再发现不支持的值，refresh 回调重入需核对，模块不勾选。
- StatePatch 事务失败适配器回归 1 个通过；6 个高优先级语义告警已根据真实移动调用/失败投影路径记录 retained 理由，保留源文件 hash 供后续失效检测。

### 本轮架构规则核对

- 本轮未修改公共 API 签名、ECS 模型、持久化格式或跨模块依赖方向；RTS/UI 拆分保留同模块注册与接口。
- 内部 Result 原样转交并保留观察责任；资源由局部 RAII 管理，成功后才转移所有权。没有新增兼容实现、软跳过或架构豁免。
- 最新 make check（base=origin/dev）与 git diff --check 通过；Windows Debug SHARED 已构建并运行定向测试。全仓人工审查、OBJECT 和其他平台验证仍未完成。

## 2026-12-03：四个 agent 协作批次

以下为最新状态；前面分批记录保留原始过程，已修项目以本节和模块行状态为准。

- cmdline_review：Create 写入失败、copyTree 错误传播、ZIP 解压边界/清理、DevServer 完整发送和路径解析、MCP 参数异常边界，已修复并验证。
- data_grid_review：Data 深拷贝赋值、LZ4 有界安全解码、zlib 官方流式 API/RAII、hex/hash 边界、Grid 坐标范围，已修复并验证。
- property_editing_review：属性输入拒绝前完整预验证、refresh 重入/销毁、行为图 pin/schema 校验、UTF-8 字幕、Level 空 native 直建，已修复并验证。
- platform_input_review：Profiler 数值/转义、键盘 span 查询、touch 64 位 ID 诊断与文档；主 agent 另修剪贴板 RAII，并补 Profiler 实现缺失导出声明，已验证。
- 并发上限包含主 agent，因此先运行三个子 agent，命令行组交付后创建第四个；共创建四个子 agent，均已交付并停止修改。

验证证据在 `build/quality-audit/2026-12-03/`：

- 刷新 64 个受头文件影响的翻译单元；最终 Windows Debug SHARED 构建通过，目标为 eve、unit_test_core、unit_test_graphics，相关七个共享库已重新链接。
- 16 个定向测试前缀，共 49 个原生用例全部通过；不是全套 CTest 或所有平台验证。
- MCP 连续畸形请求返回 -32600/-32602 且继续处理后续请求；DevServer 8 MiB 响应逐字节一致；Windows 目录 junction 指向服务根外被拒绝。普通 symlink 创建因系统权限不可用，未声称覆盖该创建方式。
- 最新 `make check`（base=origin/dev）和 `git diff --check` 通过。首次构建发现的 Profiler 导出链接问题与首次门禁格式问题均已修复后重跑。

本批仍未关闭：

- Cmdline：SDK 安装原子性、ZIP writer 错误/ZIP32 边界、Build 输出目录保护、项目名脚本转义、路径检查与打开之间的竞态。
- Data/common：base64 输出长度溢出；旧 nullptr+error 解析 API 及消费者迁移。
- Property Access：后端逐元素写入失败的完整原子性。没有用替换整个容器的方式悄悄改变脚本别名行为。
- Level Editor：工厂 native 对象回收与 buffer/target/session 借用关系必须一起迁移。
- Profiler/OS/Timer：GPU provider 撤销销毁、非有限 JSON 数值策略、SDL timer 配对。
- Keyboard/Touch：IME 坐标范围、触摸坐标事件回归、多实例事件 owner 生命周期。
- NPC AI Editing：极深图递归预算；Roster：pending request 与预算关系。
- OBJECT 链接、其他平台与全套 CI，以及清单中其他尚未逐项关闭的目录。

规则执行：新增赋值操作有 Doxygen、成本/生命周期/线程说明，使用 copy-and-swap；没有改变模块依赖方向、ECS 模型或存储 schema，没有修改依赖源码或新增架构豁免。输入边界的必要检查予以保留；重复清理和重复实现收敛到既有 owner。尚不能证明完整原子性/生命周期的模块继续保持未勾选。

## 2026-12-03：四个 agent 续批

本节更新上一批的剩余项；逐模块清单现关闭 16/203 项。其余 187 项包括已做局部修复但尚未闭环的模块，不能视为全部尚未阅读，也不能视为全部已审查。

- Cmdline：SDK 在平台独占锁内准备同卷候选，保留旧版本后发布；发布失败恢复旧版本，恢复也失败则保留恢复目录及诊断。锁只约束安装者，双 rename 存在短暂目标缺席窗口，不承诺断电或并发读原子性。ZIP 不再跳过读取失败，检查 ZIP32 尺寸/数量/偏移，使用 deflate RAII；打包入口与 Zip/Package 全部消费者统一为 Result。Create 项目名使用既有字符串引用工具。
- Data/common：Base64 解码严格限制在输入长度内；修复无 padding 尾组容量、非四倍数换行宽度及输出容量溢出。保持已有容忍非 alphabet 字节的解码契约。
- NPC AI Editing：两处递归合并为显式 DFS 栈，保持确定的指令前序和错误顺序；16,000 节点及环回归通过，此模块关闭。
- Touch/Keyboard/Profiler：事件 owner 仅由当前实例解除，真实窗口验证坐标/delta/up；IME 在激活状态变更前检查有限值和整数范围；Profiler 拒绝无法表示为 JSON 的 NaN/Inf。Touch 六文件审查闭环。
- 主 agent：Roster pending request 预留预算，失败释放预留，无限策略也保留完成计数，clear 不复用请求 serial；图形截帧临时 frame/PNG/Base64 改为 RAII，文件 close 失败可观察。

验证证据在 `build/quality-audit/2026-12-03-round2/`：

- Windows Debug SHARED 的 eve、core、graphics、npc_ai 测试域及相关七组共享库重编/链接通过。首次输入法测试缺少异常头文件已修复。
- 12 个定向前缀、56 个原生用例通过：Data 14、Roster 8、Profiler 2、行为图 4、IME 2、Touch 3、SDK 4、Android SDK 5、ZIP 6、Create 3、Package 4、实际 PNG 截帧 1。Base64 包含 1365 个长度/换行宽度组合。
- SDK 测试覆盖成功、第一次 rename 失败、发布失败恢复、双失败保留恢复目录、既有锁不删除以及实际升级/校验失败。
- 首次架构门禁指出 ZIP 旧 bool 接口，已迁移 Result 并补成本/生命周期契约；独立架构门禁通过。第二次完整门禁的 benchmark 40 秒子进程超时，停止并行构建后独立复测 42 项通过（3 项既有 POSIX 平台跳过）；最终完整 `make check`（base=origin/dev）通过，日志 `check-verified.log`。`git diff --check` 通过。

继续保留的问题：

- Roster：clearPolicy 保留旧 pending request 后，同名策略重建的请求归属尚未定义完整；不能勾选模块。
- Property Access：后端写入失败的完整原子性与外部脚本容器别名要一起解决。
- Level Editor：工厂 native 回收、buffer/target/session 借用及 GC/销毁顺序要一起迁移。
- Cmdline：Build 源/输出重叠、通用 Android 工具安装的旧 moveOrCopy、ZIP 路径策略和并发文件变动；SDK 不具备断电原子性。
- Data：历史 nullptr+error 解析接口及所有消费者的迁移。
- Profiler：缓存 GPU provider 的撤销销毁；OS/Timer：SDL 初始化/退出配对；Keyboard：事件 owner 生命周期。
- 其他未勾选目录的人工复核，以及 OBJECT 链接、其他平台和全套 CI。

规则执行：ZIP 接口与所有消费者同批迁移、使用 nodiscard Result；保持状态单一 owner，pending 计数由请求集合派生；保留必要输入边界检查。没有新增模块依赖边、ECS 模型或存储 schema，没有依赖补丁、兼容双实现、软跳过或架构豁免。没有声明裁剪层级或跨平台验证完成。

## 2026-12-03：四个 agent 第三批

当前累计关闭 18/203 个模块；新增 Roster、Level Editor。其余 185 项仍需完成各自人工审查、整改或验证，不能用机械扫描替代。

- Roster：删除策略后，未结算请求保留其策略 ID；拒绝同名重建，直到旧请求全部成功或失败结算。失败不再触发已删除策略的 fallback。由现有请求集合判定，不新增重复状态。
- Cmdline Build：统一路径身份判断，拒绝源目录、SDK/JDK/Gradle 与输出的危险重叠；Windows junction 实测覆盖。默认项目内输出仍可用，复制游戏时精确排除输出子树。复制、文件关闭、缺失/空 APK 失败均向调用者传播；预检失败保留旧输出。
- Level Editor：四类脚本工厂统一 release hook；内部适配器持有实际 buffer/target 所有权，session 可以跨 GC 和 VM 销毁安全持有目标。新增 nodiscard Result owned binding；rollback 失败保持旧绑定和 owner，目标身份准备失败不先释放旧绑定。协调器注销失败保留目标项，session 销毁先解除协调器引用。
- Keyboard/OS/Timer：成功取得 SDL 子系统引用后才发布事件或 capability；构造失败清理本实例引用；禁用拥有 SDL 引用对象的复制。测试覆盖多实例及两种销毁顺序；必要初始化检查予以保留。
- Database：Poco 事务异常转为 Result；COMMIT/ROLLBACK 成功后再改事务深度，失败后允许修复重试或回滚。浮点 SQL 字面量使用 max_digits10，拒绝 NaN/Inf 与含 NUL 字符串，避免静默精度损失或截断。

验证证据在 `build/quality-audit/2026-12-03-round3/`：

- 刷新 64 个受头文件影响的翻译单元，Windows Debug SHARED 全目标构建通过（`build-verified.log`）。集成时发现测试 CommandId 歧义和测试调用未导出的内部 runShell，均修复后重新构建；未为测试扩大内部 API 导出面。
- 13 个定向前缀、59 个原生用例全部通过（`test-results.json`）：Roster 9、Database 4、Build 9、Keyboard 7、OS 7、Timer 4、Timer provider 1、Level Editor 8、既有编辑器与脚本组合 10。
- headless OBJECT profile 配置、`eve_profile_smoke` 构建及 capability present/absent 两个程序均通过（`profile-verified.log`）。首次配置因编译器包装器切换触发 CMake 清缓存，参数丢失，未计成功；重新配置后确认缓存为 OBJECT/headless/checks ON。证据覆盖所选模块 L1 编译及契约程序 L2 链接、L3 运行；不代表完整引擎 OBJECT 链接、编辑器所有裁剪组合或 L4 行为等价。
- 最终 `make check`（base=origin/dev）通过（`check.log`），`git diff --check` 通过；平台限定的既有 POSIX 测试跳过不计作 Windows 运行覆盖。

仍未关闭：

- Database：Query/Model 借用 Connection 生命周期，exportECS 原始事务旁路，外部 SQL/自动 rollback 与深度同步，selectJson/groupByJson 验证失败前的部分修改，Repository 标识符引用及 count/distinct 契约。
- Editor：协调器销毁且 borrowed target rollback 失败时，外部 owner 生命周期无法由现有借用契约延长；多 session 注销只承诺逐项安全，已解绑的先前 session 不会整体回滚。
- Property Access 后端写入原子性与脚本别名；Data 历史解析 API；Profiler 缓存 GPU provider 撤销；Keyboard/OS/Timer 初始化失败注入及 capability 恢复再次分配失败。
- Cmdline 通用 Android 工具安装旧 moveOrCopy、路径检查到使用之间竞态、ZIP 路径策略；Build 预检后的组装失败可能留下部分输出，不宣称完整发布事务。
- 其他未勾选目录、完整 OBJECT/Release、其他平台及全套 CI。

适用规则：公共接口使用 nodiscard Result 并说明 owner、线程及回调契约；保持实际 mutable 状态单一 owner，既有借用接口不暗改所有权；新增原生组合与失败回归，并执行相关裁剪 profile。未改变 ECS 模型、持久化 schema 或依赖方向；未新增依赖补丁、兼容双实现、软跳过或架构豁免。未完成项继续保留，不作为批准例外。

### Sol 并行审查第五批与门禁修复验证

累计关闭 32/203 模块。未勾选项中包含已完整阅读但发现待修问题的模块，阅读覆盖不等于整改闭环。

- 第五批全目标 Windows SHARED 构建通过，95/95 定向测试通过。
- 门禁修复批全目标 SHARED 构建、59/59 定向测试通过；Rx/Dialogue 使用 canonical Squirrel 调用器，Mouse/NetReader 原生接口采用 Result，新增关键回归使用 REQUIRE。
- fps-arena 与 voxel-terrain 均通过真实原生 smoke：初始化完成后存活 6 秒，无错误标记。首次启动缺少 build 根 DLL 搜索路径，设置正确 PATH 后两例通过。
- make check 完整通过（默认 origin/dev）；证据 build/quality-audit/2026-12-03-sol-full/make-check-gatefix.log。之后进入第六批修改，最终交付需重跑。

第七批汇总前，三条 Sol 审查分工已有 149/185 个分配模块完成全文审查；原先已关闭的18模块不在这185项中。当前主表关闭35/203，剩余项继续整改，不把“全文读完”计为完成。各项证据见 `build/quality-audit/2026-12-03-sol-full/lane-*-status.json` 与对应逐文件报告。

## 第八批验证与第九批进行中

Windows SHARED 全目标编译通过；15/15 定向测试覆盖 Heightmap 拓扑更新、Action collision 窗口归还、Profiler 数值边界、GTS 原子替换及工厂 GC、PixelWorld atlas 双销毁顺序与转绑。pixelworld 原生示例运行6秒通过。`make check` 对 origin/dev 通过，证据 `build-batch8.log`、`tests-batch8.log`、`smoke-pixelworld-batch8.log`、`make-check-batch8.log`。该门禁之后继续产生第九批修改，不能作为最终整树门禁。

当前主表关闭39/203；三条分工中157/185完成逐文件阅读，阅读不代表整改闭环。GTS 的 Body/Shape wrapper 所有权与跨 clear 的脚本借用仍未解决，不勾选。第九批分工为 action_input、physics_editor、heightmap_target。

## 第九批源码门禁完成

第九批 `make check` 对 origin/dev 全部通过（`make-check-batch9.log`）。当前主表42/203已闭环；common额外202文件清单与实际库存集合相等，但发现的问题尚待修复，所以不勾选。三条分工目前165/185完成全文阅读（含common交接），其余继续逐文件核对。

第十批分工：材质运行时与Timer失败注入、OS与Rope、Thread与PixelWorld线程适配。继续区分只读发现、局部修复、模块闭环和最终整树验证。

## 第16批 Lane 1 更新

主表关闭 55/203 个模块，新增 Timer、Joystick、ArchSpace HD2D、Stylize Editing 与 Destruction Dust。第16批 Windows SHARED 全目标构建与 `make check` 通过。Dust、Volumetric 与同源身份定向回归首次通过，独立 RTS 失败修正后重验 2/2 通过。

## 第17批 Lane 1 更新

主表关闭 58/203 个模块，本批新增 Physics Softbody、Physics Bake Graphics 与 Font。第17批 Windows SHARED 全目标构建和源门禁重试通过，63 项定向用例首次通过。Database 的 Repository 借用回归通过，SQL 结构工作进入第18批。

## 第18批 Lane 1 更新

主表关闭 59/203 个模块，本批新增 Database。第18批 Windows SHARED 重试构建、源门禁和 15 项定向用例均通过。GraphDocument 新回归通过，Editing 的其他阶段性发布待继续审查与整改。

## 第19批 Lane 1 更新

主表关闭 60/203 个模块，本批新增 Authority。第19批 Windows SHARED 全目标构建、源门禁及 12 项定向用例首次通过。

## 第20批 Lane 1 更新

主表新增 PlatformEvent 与 Decal Editing。第20批 Windows SHARED 全目标构建、make check 与本分工相关原生用例通过。PhysicsBackend accelerator 回归通过，BodyBackend3D 两后端查询的重复实现仍待合并。另有一项 Canvas 用例归 Graphics 复核。

## 第21批 Lane 1 更新

主表新增 Agent。第21批 Windows SHARED 全目标构建、make check 与 Agent 15 项定向测试首次通过。新测试覆盖运行与回放阶段的原生 reset/step 异常，既有测试覆盖两个 Squirrel 入口与 Balance 配置失败原子性。

## 第21批 Lane 2 更新

主表关闭 65/203 个模块，本批新增 Camera Editing 与 Particles Editing。Windows SHARED 全目标构建与 `make check` 通过。两模块定向用例共 11 项全部通过，覆盖相机解绑、粒子链路和离屏预览。

## 第22批 Lane 1 更新

主表新增 PhysicsBackend。第20批验证 accelerator 注册和空成功回退。第22批 Windows SHARED 重试构建、make check 和 30 项定向验证通过，包含两后端 Body 查询投影、owning mover 与 legacy 结果隔离、原有地面支撑与斜坡约束。

## 第23至25批验证记录

主表当前关闭 71/203 模块；未勾选不等于未读。第23批 Effects、Procgen Animation、Map Editing 的完整 SHARED 构建与 34/34 定向用例、源码门禁通过。Map Editing 的独立 minimal/OBJECT 裁剪编译及符号检查通过；3d 裁剪同时暴露 Procgen Graphics Editing 缺失 provider 时零源文件问题，该模块重新打开。

第24批 Definitions 完整 SHARED 构建和 20/20 定向用例通过，`make-check-batch24-final.log` 通过。GameEvent 与 Settlement 的 13 项通过，但恢复游标与 replay/条件路径仍有待修问题，因此保持未关闭。原组合 56 项中 8 项图形失败已保留记录：修复 Vulkan 3D 开始时未消费的 Canvas 清屏状态，并为 HDR 回归补齐所需 Image 模块初始化后，23/23 图形用例通过；目标隔离、HDR 保留及 3D 读回的 3 项另通过 Vulkan 验证层。WebGPU 的原生 Dawn EVGraphics OBJECT 146 步编译通过，只作为 L1 编译证据，不代表链接或运行。

仓库工具同步消除了下载/打包失败被吞掉、无效显式配置回退，以及重复 PNG 和 C++ 词法解析实现。Android SDK 的安装失败和固定 NDK 选择、资源 atlas 的灰度透明、脚本契约 lambda 识别、头文件词法/字节计量均有对应回归。第25批正在验证 GameEvent 原位恢复、PolicyRegistry 快照所有权和事件重建、PhysicsBackend 恢复状态、Settlement replay 与条件求值；强制重编了 122 个头文件消费者，尚不以进行中的构建或门禁关闭模块。

证据目录：`build/quality-audit/2026-12-03-sol-full/`。逐文件阅读和问题明细分别保留在各 lane 报告与状态文件；这些机器本地证据不替代上方模块复核清单。完整 OBJECT/Release、其他平台运行及未整改模块仍未完成。没有批准或新增架构豁免。

## 第34至35批验证与示例补修

- 第34批完整 Windows SHARED 构建通过；67/67 Sensing、Targeting、HexMap 与 UI 编辑器定向回归通过。第35批完整 SHARED 构建通过；75/75 Sensing、StatePatch、Transaction、UI 真实示例脚本和首帧 PBR 回归通过。
- UI 主题编辑器统一删除、撤销、重做后的选择与预览投影；示例按目录 revision 重建主题列表，并显式选中 inspector 再读取编辑值，避免从 themes host 取到零值。真实 main.nut 运行回归覆盖跨 host 变化和忽略预览事件。
- StateAccess 的整数加法保留 int64 精度，溢出拒绝整批；Sensing 的圆、球、锥形计算共用私有 double 几何，避免有限大坐标平方溢出与无穷结果发布。
- Venom 原生冒烟发现首次 GBuffer 绘制早于文件纹理上传；RenderSystem3D 在场景和 Canvas 入口复用已有上传同步，覆盖阴影等更早消费。真实首帧回归通过，Venom 复测通过；没有以推迟示例绘制掩盖引擎问题。
- 三个体素示例修复手写投影的 RH_ZO 深度范围及单位矩阵残留末项。输入边沿独立于命中/悬停采样，避免持键进入对象时伪造点击；移除重复状态和未请求的参考截图覆盖。14 项示例首轮 13 过、Venom 暴露上述问题；修复后 Venom、Tactics、Tower Defense 三项复测全部通过。
- RPG balance 独立 CPU 入口拒绝数字尾随垃圾、非有限值和 float 溢出，检查报告关闭错误。独立构建补齐既有 EquipmentUpgrade/Production 和 ModulePlugin 的 canonical 源闭包；ModuleManager::vm 的原定义移动至已有 Registry 实现，避免简单状态查询拉入 Runtime/ECS。独立 Release 构建及 7/7 用例通过，包括完整平衡示例、生产成本/装备、确定性、恢复和三个非法 CLI 输入。该定义移动的完整 SHARED 重链仍待第36批。
- 第34、35批 make check 均曾发现新增代码格式问题，已按 clang-format 18 修复；最终完整源门禁仍须在当前修改冻结后重跑，不能将上述运行通过当作门禁通过。

逐目录覆盖与逐项关闭仍分开记录；所有未完成条目保持未勾选。没有架构规范例外，也没有第三方实现补丁。

## 第36至38批验证与失败路径收敛

- 第36、37、38批 Windows SHARED 完整构建均通过；第38批 37/37 定向原生回归通过，`make-check-batch38-retry.log` 的完整源码门禁通过（base=origin/dev）。先前 Sensing 私有几何函数的布尔谓词命名不明确已修正，没有修改门禁规则。
- Android CLI 构建先在拥有独占锁的同卷候选目录组装与验证，再发布；Gradle 失败、复制失败、缺失或空 APK 均保留旧产物。9 项 build 用例通过。发布为两次目录重命名，存在短暂无输出窗口；不是断电原子性承诺，恢复路径在失败时明确保留。
- PackageStore 共享 EVA/EVPACK 发布流程，临时文件有独立 owner，回调前后校验候选身份；Registry 回调复制和销毁移出锁外，卸载保持依赖闭包。6 项通过。首轮重入 case 的栈溢出经 LLDB 定位为测试框架递归打印 filesystem::path，改为同一比较结果的 bool 断言后通过，未更改业务判断。
- Window 在退出通知前撤销自己的 surface provider，Vulkan timer 只在初始化成功后发布，旧实例退出不删除替代实例。4 项生命周期用例通过。
- Fog 完整构造候选密度与 MAC 网格后再提交，非法 fixedDt 不再留下不匹配状态；Sound 区分真实 EOF 与失败/未结束零读取，拒绝部分 PCM。浏览器音频只在异步解码请求建立后登记句柄，避免同步异常遗留任务。
- WebGPU 截图统一拥有异步完成状态，失败成为可重试终态，回调不再借用请求裸指针/栈变量。原生状态回归和真实 JS handler 测试通过；独立 Dawn profile 强制重编 25 个相关对象通过，仅作 L1 编译证据，没有宣称设备执行。
- 外部素材管线移除引擎不可用时自动模拟成功、显式错误配置回退和脚本目录猜测。校验实际导出文件与结构化结果，报告写入失败返回失败；解压输入独立持有到导出结束，避免复用旧模型。25 项离线测试、ruff 与实际 bpy 本地模型导出通过。
- Unreal 关卡审查直接读取组件 world transform，不再静默近似为 actor transform；两个地形图导出先验证新候选再替换旧文件。26 项工具测试与源码门禁通过；测试使用受控 Unreal API fixture，不等同 Unreal Editor 渲染验证。API 依据为 Epic 的 SceneComponent.get_world_transform 文档。

未关闭模块和其他平台的未验证项继续保留；本批没有新增架构豁免或第三方源码替换。

## 第39至42批验证与所有权收敛

- 四批完整 Windows SHARED 构建均通过，定向原生回归分别为 43/43、31/31、76/76、27/27。第40、41、42批最终 `make check` 均通过，未以中间失败或未运行的筛选作为完成证据。
- Resource 的计划持有资源身份与引用，不再通过临时 pins 重建所有权；EVDEF 在分配前核预算，统一空 key 的读写合同。EVPACK 在远程读取前验证固定头和元数据布局；EVA writer/reader 在压缩与解码前执行对应预算。Asset 仍保留 EVPACK 限额一致性开放项。
- Result 的观察义务只在 payload 构造成功后建立，移动失败不提前转移源义务；赋值抛错时目标进入明确 Failed 空状态。强制刷新 2051 个头文件消费者后全量重编通过。另以仓库原有 producer/consumer 源链接当前 Foundation DLL，混合断言策略独立回归 1/1 通过；这不代表完整 OBJECT 路线验证。
- HD2D Editing 的 provider 缺席路径保留无运行时编辑与明确 Unsupported 发布结果，独立 minimal/OBJECT 消费者链接、运行和符号检查通过。Material Editing 使用文档拥有的任务身份及服务寿命见证，销毁只丢弃自己的任务；两模块已按证据关闭。
- Voxel Editing 统一输入类型与快照预算，DDA 在整数转换前裁剪大坐标并保留旧 tie 规则。原生回归和实际 voxel-catalog-editor 冒烟通过，原预览图未被改写；无 Voxel provider 的独立编译只记作 L1。
- Sensing 在执行期间持有不可变计划，允许自定义阶段替换注册项；EnvironmentQuery 复用编译元数据和测量缓冲，避免重复定义快照。相关用例与门禁通过后关闭模块。
- LevelDocument 先构造所有候选层再提交，保留现有 TileBuffer 地址；非法 tile size 和不可表示网格不改变原状态。历史重放先验证全部坐标，重复单元按原顺序撤销/重做。画刷越界几何仍待处理。
- TrajectoryCollision 共用已有查询状态恢复机制，换源先准备再提交；成功 world restore 使旧 session 明确失效，失败恢复保留 session。回归覆盖同数值 body id 的新世代，不靠数值 id 猜测身份。
- 工具验证覆盖基准日志单次完整运行合同、渲染对比 manifest/图片一致性、场景冒烟在连接关闭失败时仍回收自有子进程，以及 Android 暂存库预检和可选 hidapi 清理。完整源码门禁包含这些脚本测试。

证据仍位于 `build/quality-audit/2026-12-03-sol-full/` 的对应 batch 日志。全仓整改尚未完成；完整正常 OBJECT/Release 和其他平台运行仍未验证。无架构例外。

## 第43至44批验证与重复职责清理

- 第43批完整 SHARED 构建、49/49 定向原生回归及源码门禁通过。第44批完整 SHARED 构建通过；JSON 测试夹具按解析器实际拒绝重复键的合同修正后，core 重编及同一 DLL 下 67/67 定向复验通过，源码门禁通过。中间 DLL 声明、测试字段和 lambda 捕获错误已保留在失败日志中。
- 画刷按原 Bresenham 序列的步区间裁剪，保留两向 tie 和首次写入顺序，去掉每个中心的临时容器；stamp 绘制与预览共享投影。Level 格式只解析一次，属性记录由同一个拥有值校验，写入端拒绝自己无法读回的层载荷及冲突 Tiled 身份。Level Editing 已关闭。
- JSON 拥有值投影移到解析节点所有者，直接遍历成员并构造有序 map，去掉 keys 复制及逐键线性查找。Production 的四类载荷复用此入口，删去私有递归序列化再解析，保留精确 Double、Int64 类型和失败恢复原子性。
- ControlRig 的 replace/undo/redo 只通过既有 LiveTarget 提交并发布运行态，删除事务外重复编译、求值及补偿发布；失败仍保留文档、revision、playhead 和姿态。
- StatePatch 先建立 adapter owner，再登记监听器；部分回滚、显式释放和模块析构共用解绑路径。能力表透明查询消除注销时的临时 key 分配。真实脚本测试验证双接口注册、重复释放和 VM 析构后计数恢复，StatePatch 已关闭；不宣称整个系统在内存不足时无分配。
- EVPACK 统一 stored chunk 限额及解码容器容量，Asset 经剩余项复核后关闭。DistanceField 的两条法线入口共用实际采样跨度差商，非法位移在改写碰撞缓存前拒绝。
- 道路工具复用流式摘要并累加像素误差，71 项既有脚本测试通过。两条游戏检查脚本用单一退出清理路径回收自有引擎，真实受控 Bash 子进程验证失败退出码和清理；此测试不是实际玩法验收。

已读、已修、已验证和已关闭仍分别记录。未勾选模块及非模块脚本剩余项继续处理，无架构豁免。


## 第45至46批验证与资源生命周期收敛

- 两批完整 Windows SHARED 构建通过；最终定向回归分别为 59/59、66/66，最终源码门禁通过。第46批最终构建含 512 个步骤、5537 个用例索引；不将索引数量当成执行数量。
- Settlement 的数值读取保留既有十进制与十六进制合同，窄值序列化维持 v1 字节，宽整数使用 v2 十进制字符串。旧签名迁移先验证原摘要与请求；超宽序号回归去掉过期 v1 限制后通过。
- Mouse 提供真实 RGBA8 SDL 光标，明确调用期借用、返回值所有权和线程要求。provider 存在/缺席对象编译及符号检查通过，仅为 L1；真实 SDL 创建、设置、恢复默认和销毁回归通过。
- DialogueVoice 统一持有播放源的寿命见证，重绑先停止旧源，同址新对象不复活旧绑定。Localization 回调先复制输入，revision 变化拒绝提交并保留旧播放；同 revision 整体文档替换仍列入第47批，未提前关闭。
- Growth 日历按整数日与小数余量推进，先验证整次范围，空世界大跨度直接推进；新生实体遵守 ECS 延迟修改并进入下一切片。模块的逻辑身份与繁殖事务仍列入第47批。
- Spatial 四类树保留根节点外界对象并正确查询，空间哈希先准备合法桶范围与候选再提交。六个脚本工厂统一使用 common/SquirrelOwnership.h 的 VM 所有权构造，生成合同准确标识 owned；296 个真实消费者强制重编，真实 VM 回收回归通过。删除六条已经解决的元数基线，无新增豁免。
- 下载工具共享流式候选文件发布；库返回缓存/下载状态，由命令入口负责输出。两个 glTF shell 入口去掉重复 Python 实现并持有独占临时目录。五项下载回归及完整源码门禁通过，未声称整个多文件模型是原子发布。

逐项完成仍以主表和各 lane 证据为准。完整正常 OBJECT/Release、其他平台运行与未关闭模块继续保留，没有架构例外。


## 第47批验证与动画、脚本执行状态收敛

- 最终完整 SHARED 构建通过（254 步、5545 用例索引），58/58 定向原生回归与最终源码门禁通过。动画首轮夹具缺少 ONNX 输入声明，修正模型使测试实际抵达目标输出校验，未放宽错误路径断言。
- AnimClip 一次提交预建旋转轨道，保留平移、缩放与 marker；神经输出按实际 dtype、shape、字节数和有限值验证。Localization 回调后同时重查 revision 与选中语音资源，覆盖同 revision 的整体文档替换。两个模块剩余项复核后关闭。
- GrowthWorld 明确为既有 instance 所拥有的唯一世界，禁止外部直接构造及复制；这是 C++ 源码兼容性变化。逻辑出生 ID 与 reset 后确定事件序列由该 owner 分配；繁殖先准备子代再提交父体计时与事件，失败保留重试。脚本拒绝构造空 Organism，合法 spawn 保持原路径。
- Dnut 的类型回调及命名/默认命令都在调用期间持有可执行对象，自注销不销毁当前调用；复制 runtime 保持独立可变 callable 状态。恢复先验证等待游标与待处理命令的一致性，再替换执行态。20 项 Dnut 原生回归通过，模块闭环。
- 截图统一到跨平台 Python 入口，PowerShell 和地形 shell 只传参，复用标准 load.nut 与已有引擎截图 hook。候选 PNG 必须由本次引擎产生、解码成功且无运行错误后才替换旧图；失败和超时回归通过，当前 Windows basic 实际截图已查看。未宣称 Linux 图形运行验证。
- 测试工具增加实际执行数量证据，nodiscard 使用正反编译控制；Result 表发现使用同一词法掩码并计算每个调用。素材脚本移除 import-time 写入，先验证输入/编码再发布，Kokoro 在写 WAV 前完成重复运行证明；多文件发布不宣称断电原子性。

## 第48批验证进展

- 完整 SHARED 增量构建通过（308 步、5553 用例索引），104/104 原生回归通过，Commandery RTS 与实时雾均通过真实六秒存活冒烟。首次冒烟的 WSL/CRLF 和 DLL 搜索路径环境问题已记录，最终运行使用明确 Git Bash、LF 脚本及当前工作树的 SHARED DLL 根目录。
- Orders 脚本子视图使用现有完整队列 Handle、内容代次与订单 ID 实时解析；Payload 保持 Commandery 所需实时写入，clear/成功 restore/释放后旧视图失效，Event 则拥有快照。原生入口按整批事件计数预检容量，恢复校验状态链并接受合法 clearEvents 后缀。
- Fog 由 MAC 拥有可变求解状态，密度字段为统一发布的光学快照；公开查询收窄为只读。两路 froxel 发布先核验投影与光照，再共享列坐标和遍历，消除重复积分准备与无子步整场复制。缓存键跟随实际光学输入，移除不生效的历史和 wake 分支。
- Thread 复用 OwnedProviderRegistry 的代次和租约，延迟投递不会进入替换后的 Event 队列。SDL 私有唤醒直接进入本机队列，不同步执行外部过滤器/观察器；入队成功不因唤醒失败返回可重试错误，阻塞等待有界复查。真实 SDL 退役、替换、过滤与接收及 VM 回收用例通过。
- 不含 Event 的现有 crowd-thread-core-only OBJECT 配置完成 93 步构建和链接，manifest、链接输入与 COFF 符号确认 Event/SDL 未进入产物；64 agents、4 workers 的真实 CPU benchmark 校验通过。使用后恢复原 headless 配置，当前源码定义决定其派生清单，未手改派生状态。
- 道路工具消除修改其他模块全局 CASES 的副作用，原包场景按身份一一核验，缺少几何不能报告净空通过，74 项离线回归通过。测试宏的实际 MSVC/Clang 结束行与 GCC 起始行规则都纳入同一词法检查，避免多行注册静默丢失。

第48批最终源码门禁（make-check-batch48-final2.log）已通过，包含实测跨编译器行号修正。完整正常 OBJECT/Release 与其他平台运行范围不变。没有新增规范豁免。
