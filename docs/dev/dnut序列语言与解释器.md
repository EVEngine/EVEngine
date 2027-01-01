# dnut 序列语言与解释器（模块 `dnut_interpreter`）

日期：2026-09-15
层：**L1**
源码：`src/modules/dnut_interpreter/`
清单：`cmake/module_manifest/core_foundation.cmake` 的 `dnut_interpreter` 声明

## 1. 这个模块拥有什么

`.dnut` 是引擎的**作者序列语言**。本模块是它的**唯一 owner**：

| 事实 | 唯一 owner | 说明 |
| --- | --- | --- |
| `.dnut` 词法 | `DnutLexer` | 所有方言共用；不变量是「同一文件只有一个词法器」 |
| 编译产物模型 | `SequenceAsset` / `SequenceNode` / `SequenceRoute` | 通用图模型，节点类型是**字符串**而非闭集枚举 |
| 步骤词表与字段表 | `StepKindRegistry` | descriptor 是字段的唯一真相源；编译器与作者 UI 都从它派生 |
| 跨帧执行游标 | `SequenceRuntime` | 调用栈、挂起/恢复、状态捕获、执行预算护栏 |
| `.dnut` → 资产的编译 | `DnutCompiler` | `story` 与兼容 `conversation` 方言均产出同一 `SequenceAsset`；步骤合法性交给注册表 |
| 条件求值的**契约** | `SequenceConditionOutcome` | 只定义「通过/不通过 + 稳定原因」；条件系统由消费者适配 |

**不拥有**（明确不在本模块）：任何领域语义。`line`/`pool`/`story:move`/`skill` 都是
**注册项**，不是编译器或运行时里的 `switch` 分支。命令的实际执行、i18n、支付、
存档格式、表现后端都在各自的模块。

## 2. 对外六个面

| 面 | 内容 | 取证 |
| --- | --- | --- |
| 能力入（capability in） | 无。本模块不 `cap::query` 任何接口，也不调用 `getModInst`/`ModuleManager`。消费者直接链接并在自己线程上构造注册表与运行时。 | `grep -n "cap::\|getModInst\|requireModInst" src/modules/dnut_interpreter/*` → 0 命中 |
| 能力出（capability out） | 无 `cap::provide`。对外契约是**类型与函数**：`lexDnut` / `compileDnut` / `SequenceRuntime` / `StepKindRegistry`。 | 同上；`module_boundary_audit.py --capabilities` 中该模块无条目 |
| ECS + Link 数据 | 无。本模块不注册 ECS 组件、不注册 Link 种类、不创建实体。 | `grep -n "SystemContract\|LinkKind\|registerLinkKind"` → 0 命中 |
| 事件 | 唯一出口 `SequenceRuntime::setEventSink`；事件种类 `Started/NodeEntered/Blocked/Stepped/Resumed/Ended/Failed`，同步派发、无锁、不得重入。 | `SequenceRuntime.h` 的 `Event` / `EventSink` |
| 脚本绑定 | **无 SCRIPT 声明**。脚本面由消费者提供：`rpg` 绑定 `eve.rpg.newStorySession(...)` 等。 | manifest 中该模块无 `SCRIPT` |
| 工具协议 | 无 MCP/LSP/DAP 方法。 | — |

**跨模块包含**：公共头只包含 `common/Result.h`、`common/Value.h` 和本模块头。
不包含 `decision`、`dialogue`、`rpg` —— 条件求值通过 `std::function` 契约注入。

## 3. 裁剪声明

- **L1 编译期**：`dnut_interpreter` 的源文件不参与编译时，`dialogue`/`rpg` 的 TU 会
  因找不到头而失败——它们是**硬依赖**（`DEPS`），不是可选依赖。
- **L2 链接期**：`rpg` 的 `RpgDialect.cpp` 调用 `compileDnut`、`SequenceRuntime::start`、
  `StepKindRegistry::registerStep` 等非 inline、非虚函数，产生**未定义符号**，因此
  关掉本模块后 `EVRPG` 无法链接。这是 `R-BOUND-2` 判据表「调 B 的非虚、非 inline
  成员函数」一行。
- **L3/L4**：本模块没有运行时可选性——它要么被编入，要么消费者无法编译。因此
  不声明 `GROUP`（与 `rpg` 一致，只随完整构建进入），也不需要 present/absent 双 profile。
- **符号引用证据**：`rpg/RpgDialect.cpp` 对 `eve::dnut::compileDnut(...)`、
  `eve::dnut::SequenceRuntime::start(...)` 的调用即符号引用；`include` 图不作为判据
  （`R-BOUND-1`）。

## 4. 语言表面

```
document   := block*
block      := ('story' | 'common') IDENT modifier* '{' statement* '}'
            | <其他方言的顶层块，直接跳过>
modifier   := 'repeatable' | 'version' '=' INT
statement  := step | ifStmt | choiceStmt | loopStmt | parallelStmt
            | 'break' | 'continue' | 'label' IDENT | 'jump' IDENT
            | 'call' IDENT | 'common' IDENT | 'wait' … | 'end'
step       := IDENT (IDENT '=' value)*
ifStmt     := 'if' condition block ['else' block]
choiceStmt := 'choice' '{' ('option' STRING ['when' condition] block)+ '}'
loopStmt   := 'loop' block
            | 'loop' 'while' condition block
            | 'loop' 'times' '=' value block
parallelStmt := 'parallel' '{' ('lane' block)+ '}'
value      := STRING | NUMBER | 'true' | 'false' | IDENT | '-' NUMBER
condition  := 比较 / '&&' / '||' / '!' / '(' ')'
```

- `story` / `common` 之外的顶层块（`pool`、`conversation`）被**跳过**，因此一个文件可以同时
  容纳其他方言而不被本编译器拒绝。顶层 `common` 与 `story` 产出同一 `SequenceAsset`
  （默认 `repeatable`），供 `call` / `common` 语句调用（CallCommonEvent）。
- 控制流关键字：`if` / `choice` / `call` / `common` / `wait` / `end` /
  `loop` / `break` / `continue` / `label` / `jump` / `parallel`；它们分别下降到
  `branch` / `choice` / `call` / `wait` / `end` / `loop` / `break` / `continue` /
  `label` / `jump` / `parallel`(+`join`) 节点。**步骤类型不是关键字**：
  `mark`、`skill`、`story:move` 一样由注册表声明。
- `parallel` 的 lane 只支持领域步骤、`wait`、`label`、`jump`；嵌套 `if`/`choice`/
  `call`/`loop`/`parallel` 在运行时拒绝（保持单游标 fork-join）。
- 条件编译为 `eve::Value` 对象：`{var,op,value}`、`{all:[…]}`、`{any:[…]}`、`{not:…}`，
  `op ∈ eq|ne|gt|lt|ge|le`。**求值器由消费者注入**：语言核心不知道 `switch.x` 是什么。

### 4.1 编译错误恢复

单个语句失败时，编译器同步到下一个可能的语句起点继续，因此一次编译能报出多个
错误（例如一个块里两处拼写错误会得到 2 条诊断）。**含错误的文档不发布资产**：
`RpgStoryCatalogue::replaceFromDnutStrict` 在 `hasErrors()` 时保留上一份目录。

## 5. 步骤注册表契约

```cpp
StepKindDescriptor {
  type, displayName, category,
  shape(Instant | Await),
  fields[{name, type(String|Number|Integer|Boolean|Any), required}],
  validate(node) -> Result<void>      // 跨字段的领域不变量
}
```

- `Instant`：必须绑定 handler；`validate` 会拒绝「instant 但没有 handler」的声明。
- `Await`：可以**不绑定 handler**，此时运行时挂起、宿主呈现后用
  `SequenceRuntime::advance()` 确认；绑定了 handler 的 `Await` 可以返回 `Blocked`
  并在之后用 `resumeStep(value)` 继续。
- 字段校验是**严格**的：未声明的字段被拒绝。这是刻意的——拼错的字段名不会静默
  变成一个永远为空的属性。
- `validate` 是跨字段规则（「`learn` 与 `forget` 恰有其一」）的落点，因此这类
  错误在**编译内容时**报出，而不是等玩家走到那一步。

### 5.1 `StepContext::host`

语言核心不理解消费者的领域对象。消费者在运行时上装一个不透明指针
（`setHostContext`），核心原样转发给 handler。`rpg` 用它传 `RpgStoryBinding*`。
这保持了「核心零领域依赖」，代价是一个需要文档说明的 `void*`。

## 6. 所有权、生命周期与线程

- `SequenceAsset` / `StepKindRegistry` 归调用者所有。`SequenceRuntime` 持有
  **借用**指针，调用者必须保证它们在运行时存活期内有效。
- `RpgStorySession` 在 `begin` 时**快照整份目录**，因此热替换不会让活动会话悬垂。
- `captureState` 存的是**稳定引用**（`asset id` + `version` + `node id` + bindings +
  locals），不是指针。`restoreState` 通过资产解析器重新解析，并在 `version` 不匹配时
  明确失败。
- 所有方法都是**owner 线程专属**，不做同步；事件回调同步派发，且不得重入运行时。
- 执行预算 `kExecutionBudget = 10000` 是内容写出死循环时的唯一护栏：超预算失败而不是挂死。

## 7. 已知债务（显式登记）

| 债务 | owner | 原因 | 移除条件 |
| --- | --- | --- | --- |
| `SequenceDocument`（作者字段反射）尚未落地；dialogue 的兼容 `ConversationDocument` 仍有手写字段投影 | dnut_interpreter | 本轮优先完成编译器、运行时与 `DialogueFlow` 的唯一控制流 owner 切换；兼容作者 API 暂时直接编辑 `SequenceAsset`，不拥有执行语义 | 作者 UI 改为从 `StepKindRegistry::payloadSchema` 派生字段后删除兼容投影 |
| `parallel` lane 内嵌套 `if`/`choice`/`call`/`loop`/`parallel` | dnut_interpreter | 阶段 4 先交付 fork-join + 宿主 `wait`；嵌套结构化控制需要每 lane 独立调用栈 | 有产品用例且补齐 per-lane 调用栈后删除 |
| `rpg::StoryEvent`（JSON 闭集）与 `.dnut` 故事并存 | rpg | 既有 JSON 路径有测试与线格式兼容要求；`rpg-classic` 已切到 `.dnut`，JSON 降为兼容门面 | 无外部消费者依赖 JSON 时删除 |

债务没有第二真相源：`.dnut` 的语法、模型与游标只有本模块一份实现；
`StoryEvent` 是**另一种内容格式**，不是同一事实的第二份表示。

## 8. 验收

```sh
python3 scripts/check_module_manifest.py
python3 scripts/module_depgraph.py --check --check-layers
build/win32-debug/test/unit_test.exe "dnut.*"
build/win32-debug/test/unit_test.exe "rpg.dnut.*"
```

## module-interface: dnut_interpreter

- 能力输入与输出：解释器同步调用宿主显式绑定的资产解析器、条件函数和 step/command 回调，无 capability 注册。
- 数据与 Link：调用方拥有资产与词汇表。运行时借用已解析资产，拥有游标、参数、调用栈和等待状态。注册表持有回调，当前调用保留同一个回调实例到返回，允许自注销而不重置可变捕获。
- 事件：恢复拒绝保留旧游标与瞬态，不发布事件。成功恢复先发布完整候选，再通知已恢复的待处理命令。
- 脚本：底层解释器无直接 VM 工厂，现有游戏模块按各自接口提供解释器。
- 工具协议与存档：无独立 MCP 功能。沿用 eve.dialogue.runner v2/v3，v2 不含循环或并行栈。恢复用当前资产验证栈和等待关联，不重发已派发的命令。
