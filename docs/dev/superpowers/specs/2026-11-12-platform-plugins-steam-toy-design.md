# 平台插件接入与发布设计：Steam 首版及 Toy 迁移

日期：2026-11-12  
状态：用户已于 2026-11-12 批准；按里程碑实施，验证状态见实施记录  
范围：项目级插件声明、运行时生命周期、插件产物、平台导出、Steamworks 接入与 Toy 迁移  
设计责任：EVEngine 插件机制维护者；平台实现由各插件维护者负责

实施进展：[项目包管理](../../validation/2026-11-12-project-plugin-packages.md)、[原生生命周期](../../validation/2026-11-12-project-plugin-runtime.md)、[Steam 运行插件与离线验证](../../validation/2026-11-13-steam-plugin.md)。这些记录区分已验证范围和未完成退出条件。

## 1. 设计结论与评审入口

Steam 集成作为独立平台插件交付。引擎提供平台无关的安装、项目解析、生命周期接线、诊断和打包机制；Steam 插件提供 Steamworks 业务接口与 SteamPipe 导出工具；Toy 复用同一工作流，保留 WebAssembly/JavaScript 适配实现。

目标用户体验是：安装插件、填写应用配置、运行游戏或选择平台导出。普通 EveScript 用户无需编译 C++、手写动态库路径、每帧驱动 SDK、复制运行库或维护独立导出工程。

本文全部新增命令、文件格式和接口均为拟议设计，不代表当前版本已实现。示例版本、AppID、DepotID 和摘要都是占位值，不可直接用于发布。

建议先审阅 §3 用户流程、§5 配置真源、§7 生命周期、§11 打包发布、§16 待审决策，再审阅实现边界与验收矩阵。

### 1.1 成功标准

- 一个纯脚本游戏安装 Steam 预编译插件后即可运行，首次接入不要求本机 C++ 工具链。
- 游戏代码只表达业务；平台初始化、回调泵和退出由宿主自动管理。
- 同一游戏可输出普通桌面版、Steam 版；Toy 支持后可从同一项目输出 Toy 版。
- 本地服务不可用、插件损坏和目标不支持是不同的可观察状态。
- 导出目录中的插件、依赖和游戏来自同一锁定解析结果，并经过目标运行时验收。
- 至少 Steam、Toy 两个真实平台接入后才冻结通用扩展接口；第一个平台通过不等于机制稳定。

### 1.2 首版范围

Windows x64 Release Steam 路线优先：安装与锁定、声明式加载、会话与状态、身份、成就及基本统计、Overlay 事件、依赖复制、SteamPipe 配置导出、独立上传、测试分支安装验证。

Linux x86_64、macOS 两种架构、Toy 新机制迁移属于后续里程碑；设计阶段明确契约，未验证前不得标记支持。Steam Input、大厅、网络、创意工坊、DLC、直接云存储 API 和通用跨平台成就接口不进入首版。

Auto-Cloud 配置说明进入首版；不把它包装为游戏内异步云存储接口。图形化编辑器可稍后消费同一配置与命令服务，不另建配置真源。

## 2. 当前实现与证据边界

| 已检查位置 | 当前事实 | 设计影响 |
| --- | --- | --- |
| `src/modules/plugins/Plugins.h/.cpp` | 按路径加载动态库、调用注册入口、支持新代次绑定；二进制驻留到进程结束 | 复用加载核心，补项目解析与生命周期；平台会话不直接使用二进制热替换 |
| `src/engine/common/ModulePlugin.cpp` | 注册、脚本绑定发布及失败恢复；初始化器受注册事务约束 | SDK 登录、线程启动等外部副作用不得放在插件注册入口 |
| `cmake/EVEnginePlugin.cmake` | 通过 `add_eve_plugin` 构建共享库；依赖匹配宿主 SDK | 首版维持精确 SDK 兼容，不承诺跨版本稳定 C++ ABI |
| `plugins/ssui-generation/README.md` | 用户手动构建、安装、加载、配置；显式管理有状态客户端 | 证明原生插件可行，也说明仅有动态库加载不足以形成完整平台体验 |
| `src/engine/cmdline/Package.cpp` | 复制运行时和部分平台依赖，生成 `game.eve`，执行 30 帧验收后发布 | 接入插件文件图和完整候选验收，保持原子发布 |
| `src/engine/cmdline/zip_writer.h` | 每文件 DEFLATE；遍历收集后未排序 | 要建立确定性排序和更新体积实验，不能假定整包全量重下载 |
| `src/engine/cmdline/Run.cpp`、`src/scripts/load.nut` | 运行、配置、图形初始化和主循环已有生产入口 | 在真实启动与循环边界接线，不让游戏另写平台循环 |
| `docs/dev/validation/2026-10-30-toy-webgpu-runtime.md` | 独立 EVEngine-Toy 导出器、外部 Toy 插件、真实 WebGPU 运行与托管验证记录 | Toy 是第二个真实对象；须取得独立仓库再审查其具体接口和迁移写集 |

设计初稿未审查 Toy 独立源码，不能把使用不便归因于某个已确认缺陷。实施阶段已取得固定 revision 的源码取证，见 [实施记录](../../validation/2026-11-12-project-plugin-packages.md)。本文迁移方向须结合该取证执行；仍未做 Steam 账号、真实 SDK 二进制或上传验证。

## 3. 面向游戏开发者的完整流程

### 3.1 安装与配置

拟议命令：

```sh
eve plugin add steam --version 1.0.0
# 交互收集 AppID；只有需要导出时再收集对应目标的 DepotID。
eve plugin configure steam

eve plugin doctor steam
eve run mygame
```

命令作用于显式项目路径或当前项目根；歧义时要求指定项目，不猜测父目录。安装使用受信任来源的预编译包；离线包通过 `eve plugin add --from <package>` 进入同一校验与事务路径。

安装配置必须可通过非交互参数执行；CI 参数缺失即结构化失败。首次没有任何受支持的匹配产物时，诊断列出缺少的 SDK/平台/架构组合。源码构建是插件开发者流程，不在用户首次运行时自动触发。

`doctor` 显示：安装与兼容性、配置有效性、依赖路径、服务可用状态、目标支持情况及修复动作。普通检查不重启 Steam、不上传、不修改用户平台会话；需要真实 SDK 会话检查时使用单独显式检查选项。

### 3.2 运行与脚本使用

启动时自动解析、校验、加载和初始化。用户不调用 `loadPlugin`、`SteamAPI_Init`、`RunCallbacks` 或 `Shutdown`。

拟议脚本形状，使用公共 Result 投影：

```squirrel
local acquired = eve.Steam();
if (!acquired.ok) throw acquired.status.summary;
local steam = acquired.value; // 会话代理，不创建第二个 Steam 会话

local started = steam.unlockAchievement("FIRST_WIN");
if (!started.ok) {
    print(started.status.summary + "\n");
} else {
    // 保存 started.value；后续轮询其完成状态并消费最终 Result。
}
```

`eve.Steam()` 是拟议的绑定工厂而非当前默认 Module 构造语义，需为 Result<会话代理> 增加并验证明确的绑定适配。脚本示例必须由真实示例测试后才能进入用户手册。

未声明 Steam 的普通构建不发布 Steam 绑定；声明并加载成功但会话不可用时，代理仍可读取状态，业务操作返回 `Unavailable`。同一游戏若支持普通版与 Steam 版，平台绑定只在相应项目 adapter 中使用，玩法代码接收游戏自有的回调/窄接口，不在每帧探测绑定是否存在。

### 3.3 导出与上传

```sh
eve package mygame --target steam-windows -o dist/mygame-steam
eve publish steam --from dist/mygame-steam
```

`--target` 选择项目导出配置；Steam 为平台渠道，Windows x64 为 OS/架构，二者不能混成一个平台枚举。导出自动解析匹配 SDK，支持显式 SDK 根覆盖并验证匹配。

输出默认仅覆盖准备、验收和本地发布。上传独立执行；不会隐含正式上线、修改默认分支、发布商店页面或配置 Steam 后台。首次上传需 Steamworks 身份与权限，交互认证由官方工具完成。

### 3.4 编辑器体验

未来提供项目设置中的“插件”和“导出”界面，分别调用相同解析器、schema 和命令服务。界面列出可用/不可用状态、配置字段错误、目标产物和发布回执。不向普通用户显示链接器开关、回调泵或模板目录等实现参数。

## 4. 架构、职责与目录归属

```text
项目声明 + 锁文件 + 导出配置
               |
       插件解析/兼容校验/准备计划
          /                  \
运行时 composition root      开发工具 composition root
  |                            |
平台会话 + 脚本绑定           包装/导出/上传工具
  |                            |
Steamworks / Toy bridge       目标运行目录 / SteamPipe / Toy 包
```

- 通用运行机制放在既有 `plugins` 宿主；工具实现放在既有命令行工具域，按职责拆 TU，不新增泛化 `platform` 大模块。
- `common` 仅放跨宿主必须共享的最小值类型/消费方接口。Steam 枚举、AppID、DepotID、业务类型、厂商头文件不进入 common。
- 平台插件独立仓库维护源码与发行包。可先在明确试验目录验证，再按仓库归属发布；不同时维护两份实现。
- 原生动态库、Web 静态适配和开发工具组件共享一个插件身份与版本，但分别声明各自目标产物。
- 内置模块清单仍由 composed CMake manifest 唯一声明；外部插件包清单只声明外部产物、生命周期与依赖，不复制内置模块依赖图或 boot list。
- 构建时接入 Web 插件使用已有外部插件/构建扩展入口；若现有入口不足，扩展一个正式入口，不修改生成的 `load.nut`、不注入第二套模块表。
- CLI 通过消费方声明的导出接口调用插件工具组件。厂商工具代码不得从基础运行模块向上 include。

首版工具扩展采用明确绝对路径、版本化 JSON 请求/响应的独立进程协议；不拼 shell 命令、不使用全局 PATH 自动猜插件可执行文件。工具进程可崩溃，运行时不得因此被加载。协议只接受已解析的 owning 数据和候选目录，标准输出承载协议、标准错误承载日志；损坏响应、非零退出或超时均失败。插件工具是用户安装的受信任代码，并非沙箱插件。

## 5. 配置、清单与单一真源

### 5.1 文件职责

| 文件/产物 | 权威内容 | 提交策略 |
| --- | --- | --- |
| `eve-project.json` | 插件依赖意图、按插件 schema 校验的业务配置、导出目标 | 提交 |
| `eve-plugins.lock` | 解析出的精确版本、来源、目标 SDK 身份、目标产物摘要 | 提交；不保存本机绝对路径 |
| 插件包的 `plugin.json` | 包身份、兼容条件、运行/工具产物、依赖、配置 schema 入口 | 随包发布；唯一包元数据 |
| 本机插件缓存与工具设置 | 安装路径、外部 SDK 根、SteamCMD 路径、认证引用 | 不提交、不打入游戏 |
| 候选目录的生成运行计划 | 从上面投影出的运行配置与文件图 | 派生产物，不可手改 |

项目声明独立于 `config.nut`，因为宿主需要在游戏代码与图形初始化之前解析插件，也需要在不执行任意游戏脚本的情况下导出。`config.nut` 继续管理现有游戏配置；禁止再增加一份可写的 `config.plugins` 或重复 AppID。后续编辑器写同一个项目文件。

无项目声明的既有游戏继续沿用原有运行/打包行为。`plugin add` 在既有游戏根创建项目声明，不重写游戏脚本。

### 5.2 项目示例

```json
{
  "schema": "eve.project",
  "version": 1,
  "plugins": {
    "steam": {
      "version": "1.0.0",
      "config": {
        "schema": "eve.steam.config",
        "version": 1,
        "appId": 123456,
        "availability": "optional"
      }
    }
  },
  "targets": {
    "desktop-windows": {
      "os": "windows", "architecture": "x86_64",
      "configuration": "Release", "plugins": []
    },
    "steam-windows": {
      "os": "windows", "architecture": "x86_64",
      "configuration": "Release", "plugins": ["steam"],
      "exporter": "steam",
      "settings": {
        "schema": "eve.steam.export", "version": 1,
        "depotId": 123457, "launchMode": "steam"
      }
    }
  }
}
```

开发态 `eve run` 默认启用项目声明的插件；导出只启用目标的显式插件列表和必需依赖闭包。目标中缺失插件、闭包环、同名插件重复解析、路径冲突均拒绝。

`availability=optional` 仅允许已完整安装的插件在外部服务不可用时继续运行。不会允许缺包、错误 ABI、损坏摘要、无效 AppID 格式或配置解析失败。Steam 导出必须包含 Steam 插件，但是否允许无会话游玩仍沿用游戏选定策略，不等同于 DRM。

首版 `launchMode` 为导出策略：普通运行不主动重启 Steam；Steam 发布版在启动早期请求通过 Steam 重启。该设置只在生成计划中投影，不改变 AppID 真源。打包验收的行为见 §11.3。

### 5.3 Schema、迁移与事务

所有文件和跨进程消息有稳定 schema id/version。项目、lock、包清单、生成运行计划、工具请求/响应、导出回执分别为 `eve.project`、`eve.plugin.lock`、`eve.plugin.package`、`eve.plugin.runtime-plan`、`eve.plugin.tool.request/response`、`eve.platform.export-receipt`，初始版本均为 1。工具握手独立协商协议版本。

v1 拒绝未知字段和未知版本；显式 `extensions` 字段可保留第三方命名空间数据，未声明该字段的格式不得自动接受扩展。插件配置由插件唯一 schema/codec 校验；JSON、脚本与编辑器复用投影。迁移支持当前与前一个已发布版本；无历史版本时不发明 v0。超窗口迁移使用显式工具。

安装先下载、校验、解包到临时目录并建立完整候选，再以项目级锁和可恢复事务日志提交项目文件与 lock。多文件更新不宣称单次 rename 原子性：读者遇到未完成事务必须先恢复或拒绝，不读取新旧混合状态。崩溃恢复保留上一完整版本；日志自身为 `eve.plugin.install-transaction` v1。配置失败不变更已运行会话。

## 6. 插件包、兼容性与 SDK 分发

插件包至少声明：稳定 id、版本、包 schema、受支持宿主 SDK 身份、插件协议版本、OS、CPU、配置、工具链/运行库 ABI、后端/宿主种类、内容摘要、依赖、入口、生命周期需求和许可证清单。

首版以同一 SDK revision/build identity 精确匹配，包含模块 linkage/profile 对插件导出符号的影响；不能只比较语义版本号。Release/Debug 不混装，Windows `win32` 历史名称不能推断为 32 位。浏览器静态产物还要验证 Emscripten 与异常/线程配置。

包分为 runtime 和 tools 两个可独立获取组件：玩家目录仅安装 runtime 闭包，SteamCMD、上传脚本、头文件与链接库不进入玩家目录。开发机器可同时安装不同目标组件；目标解析结果由 lock 固定。运行与打包不联网获取插件；获取/更新只能由显式安装命令执行。

下载来源由受信任发行索引或用户显式指定的本地包给出。摘要提供完整性与锁定，不冒充来源认证；首版不支持任意未知源的静默发现执行。解包拒绝绝对路径、`..` 越界、链接逃逸、重复路径、大小写碰撞和超限包。缓存中的已发布版本不可就地修改。

Steamworks SDK 原样由插件维护者的授权构建环境提供，通过路径参数接入。源码修复遵循依赖仓库所有权要求；不补丁注入、不复制修改版头文件。最终只分发协议允许的运行库；是否能分发某些开发文件由实际协议审核决定。若预编译插件分发条件不成立，发行前必须解决授权或调整交付方案，不能把“用户无需编译”标成已达成。

## 7. 运行时生命周期与状态机

### 7.1 两段启动

早期引导读取项目与生成计划、校验插件元数据，选择可接受当前 SDK 的原生或静态适配，装载注册但不启动外部服务。之后的显式启动阶段才能请求 Steam 重启或初始化外部 SDK。

```text
定位项目 / 挂载游戏归档 / 校验声明与锁
→ 准备插件、注册最小绑定和生命周期参与者
→ preGraphics：重启判断、SDK 会话启动
→ 创建图形与游戏 VM，连接会话代理
→ 执行游戏初始化
→ 帧循环中的平台 pump / 完成事件派发 / 游戏 update
→ 停止接单、游戏退出清理、撤销订阅与 VM 绑定
→ 停止平台会话、销毁其余宿主资源
```

上图为目标顺序，不声称现有 `Plugins::loadPlugin` 已能早于 VM 工作。实现必须把“原生注册”和“VM 绑定发布”拆成同一加载核心的两个受控阶段：早期注册保存绑定描述，VM attach 后才发布。已有手动加载入口仍调用同一核心，不复制 loader；Steam 有状态会话不允许从手动加载路径再次创建。

图形启动失败时仍逆序释放已启动会话。成功请求 Steam 重启返回强类型 `RestartRequested`，宿主干净退出，不继续游戏初始化；它不是启动失败，也不能被包验收当作成功运行。

### 7.2 状态与唯一 owner

```text
Declared → Validated → Registered → Starting → Ready
                                      ├→ Unavailable（仅允许的外部服务缺席）
                                      ├→ RestartRequested → Stopped
                                      └→ Failed
Ready / Unavailable → Stopping → Stopped
```

宿主的插件会话 coordinator 唯一拥有进程级会话和启动状态；Steam 插件 session 唯一拥有 Steam callback 注册、平台调用及待完成请求。ModuleManager 只负责已有模块与绑定注册，不成为第二会话 owner。每进程仅允许一个 Steam AppID；第二 Runtime 使用相同会话的独立 VM 绑定，不重新 Init；不同 AppID 返回 Conflict。

首版可用性在启动时确定：初始化失败后不每帧重试 Init。Ready 后 Steam 网络离线不等于会话销毁，以操作结果/连接状态表达。需要重新初始化时重启进程；将来若做显式重连，单独设计完整状态转换。

### 7.3 帧、线程与重入

宿主每个呈现/宿主循环 tick 调一次平台 pump；即使游戏暂停也继续，不能挂在暂停后不再执行的玩法 `eve_update` 中。多个 VM 共享一次进程 pump。启动时解析并缓存类型化参与者序列，热路径不做字符串查找、capability 扫描、模块懒取或下载。

Steam 回调在主线程 pump 中进入插件，先转成 owning 完成数据，再在固定派发阶段交给脚本；不在 SDK callback 栈直接执行未知脚本。队列快照派发，新增订阅下一轮生效；取消订阅在后续调用前生效，自取消安全，禁止递归 pump。业务 API 可在事件回调中提交下一请求，但完成不会同栈回调。

队列必须有界：首版每 session 最多 128 个活跃请求、1024 个待派发通知。接单时预留终态容量；满载返回 ResourceExhausted，不丢终态。重复状态通知允许合并为最新状态并计数，业务完成不合并。单次派发最多 256 条，余项留待下一 tick；可配置测试时钟验证延迟，不在此承诺帧时长。

### 7.4 退出和两种热重载

1. coordinator 停止接受新操作。
2. 游戏退出清理期间代理仍可读状态和消费完成；新网络写入返回 ShuttingDown。
3. 撤销各 VM 的订阅、完成 listener 和会话代理连接，再销毁 VM。
4. session 对剩余任务发布 Cancelled/Aborted 本地终态并注销 SDK callback；后台工作取消并 join。
5. 释放平台 SDK 和 session；不得要求析构隐式持久化业务数据。

显式 shutdown 返回 Result，错误被宿主消费并记入退出报告；析构仅 noexcept 资源兜底释放。退出不保证远程提交完成，游戏应在正常流程消费最终结果。

脚本软重载保留进程会话；旧 VM epoch 的订阅失效，不把旧闭包带入新 VM。没有持久化业务身份的请求不自动重放；已送出的请求可能继续产生远端效果，但新 VM 不接受旧回调。

Steam 原生二进制首版禁止进程内 reload，返回 RestartRequired 并保持当前会话不变。旧手动插件、SSUI 的代次重载契约继续有效，平台 session 不复用那条有状态热替换路径。

## 8. 句柄、所有权与确定性

| 对象 | owner | 失效检测与两种销毁顺序 | 恢复策略 |
| --- | --- | --- | --- |
| PluginSessionHandle | coordinator | generation；代理先销毁只解除引用，session 先停则代理操作返回 Unavailable/StaleHandle | 进程重启创建新代次 |
| SteamSessionProxy | 所属 VM 的绑定域 | 不拥有 SDK；VM epoch + session generation 校验；session 不保留 VM 裸指针 | 软重载重新获取 |
| PlatformOperationHandle | session 请求表 | index/generation；VM 先退出则取消本地观察，session 先退出则终态取消；每请求仅一次本地终态 | 不序列化、不自动重放 |
| Subscription | VM 绑定域/调用方 token | 取消或 epoch 失效，派发前复核；session 先停撤销全部，订阅先销毁解除监听 | 新 VM 显式重建 |
| ExportJobHandle | 工具宿主任务域 | 工作进程退出/取消均有终态；宿主先关则终止并回收子进程，候选不发布 | 仅显式恢复已验证产物 |

复用已有 generation handle 与 capability owned/lease 机制，不建立第三套跨模块 provider registry。session 的请求槽表只管理本域操作身份，不承担 provider 发现。普通 C++ 同步借用用引用；跨帧使用上述 handle，worker 只接收 owning 数据。

平台 I/O 明确非确定性，不进入确定性 simulation/replay。Gameplay 所需外部结果只能经游戏 adapter 在明确模拟 tick 接纳；replay 回放已记录业务结果，不重新调用 Steam。插件不引入 ECS System、实体继承或跨域 ECS Link。

超时使用宿主注入的单调时间源，测试提供假时钟；网络时间不充当模拟 dt。首版没有业务 RNG；如以后增加重试抖动，使用命名、注入的独立流。成就请求默认 30 秒本地等待期限，超时代表结果未知而非证明远端未生效。

## 9. Steam 首版 API 契约

### 9.1 身份、状态和业务操作

| 拟议入口 | 返回与含义 | 成本/执行方式 |
| --- | --- | --- |
| `eve.Steam()` | Result<会话代理>；不创建新会话 | 一次绑定查询，初始化时保存 |
| `state()` | owning 状态快照，含稳定原因与会话/连接状态 | 本地查询，不触发初始化或联网 |
| `user()` | Result<UserSnapshot> | 本地身份快照；SteamID 使用十进制字符串边界表示，避免数值精度/符号问题 |
| `unlockAchievement(id)` | Result<OperationHandle> | 校验后排队；批次提交，稍后产生最终结果 |
| `setIntStat(id, value)` / `setFloatStat(id, value)` | Result<OperationHandle> | 强类型操作，不用无类型字典混合值 |
| `achievement(id)` | Result<AchievementSnapshot> | 只读已就绪缓存；不会隐式网络刷新 |
| `operationStatus(handle)` | Result<Pending 或终态 Result<Receipt>> | 本地轮询；终态查询可重复且不重复提交 |
| `releaseOperation(handle)` | Result<void> | 释放已完成槽；活跃任务须先取消 |
| `cancelOperation(handle)` | Result<void> | 取消本地等待；明确不保证撤销已发送的 Steam 写入 |
| `openOverlay(page)` | Result<void> | 提交打开请求，不能解释为已显示 |
| `subscribeOverlay(listener)` | Result<Subscription> | 主线程，epoch 管理的可撤销订阅 |

所有拟议失败操作使用 `[[nodiscard]] Result` 和公共 SquirrelBinding 投影，不加静默 bool 或 `lastError`。实现必须为 API 补齐 Doxygen 的 ownership/lifetime/thread/reentrancy、准确脚本实参数和昂贵入口 `@cost`。

Operation 终态保留至显式 release 或 VM detach；活跃请求和未释放终态共同受槽上限约束，不能隐式淘汰用户仍持有的 handle。遗忘释放时返回 ResourceExhausted 并给出诊断。首版不另造 Promise 系统；可在现有异步设施确认后提供同一操作的脚本等待投影。

### 9.2 成就与统计的异步真实性

当前锁定 Steamworks SDK 的适配器负责判断用户统计缓存何时可读；不得依据旧 SDK 记忆假设初始化后立刻可读。缓存未就绪返回 NotReady，不伪造默认值。

插件按 session 串行化统计提交批次：同一派发周期内接收的操作形成不可变批次，正在提交时新操作进入下一批；不跨批复用归因。Steam 回调若只给应用级状态，必须由内部 batch id 将结果映射到具体请求，不能为每个 API 调用伪造独立远端确认。

本地接受、SDK 本地缓存更新、提交确认是不同阶段。最终成功表示当前 SDK 所提供确认层级的成功，回执写明层级，不承诺跨设备即时可见。未定义成就、统计类型不符、权限/配置问题分别返回稳定诊断。写入校验在改变 SDK 缓存之前完成；批次失败时缓存失效并经官方刷新路径重新建立，避免把残留写入混入下一批。

对已经发给远端的写入不承诺事务回滚或 exactly-once。超时后标记 OutcomeUnknown，迟到回调只能协调内部批次，不第二次完成已终态请求；对不支持幂等的增量操作不自动重试。首版提供绝对值 set，不提供自动重试的 increment。

### 9.3 诊断分类

错误码沿用 common 的 Status/Diagnostic 词汇；平台细分原因放在结构化 details 的稳定 `reason`，例如 `steam.client_unavailable`、`steam.app_context_invalid`、`steam.stats_not_ready`。下面的语义名在实现时映射到现有枚举，不能为了命名创建第二套 Result：

- PluginNotInstalled / IncompatibleArtifact / IntegrityMismatch / InvalidConfig：项目准备失败，必需/可选均停止。
- Unavailable：已校验插件的外部服务不可用；按 availability 决定是否继续。
- NotReady / Unsupported / Conflict / StaleHandle：调用方可据此决策。
- Cancelled / Timeout / OutcomeUnknown / ShuttingDown：异步与退出状态，不能简化为 false。

Steam SDK 未区分的底层原因不得被插件猜成精确事实。日志展示可读说明，但程序按 code/reason 分支，凭据和会话票据必须脱敏。

## 10. 六面边界与连接机制

### 10.1 module-interface 评审条目（设计态）

以下为本设计的边界声明，实施时以接口源码、注册点、生成绑定契约和测试为事实源；不创建平行 JSON 架构目录。

| 边界面 | 通用插件机制 | Steam 插件 |
| --- | --- | --- |
| E1 能力出 | 已解析运行/导出扩展；未安装时不注册 | session 启动参与者、Steam 绑定及导出工具；未选目标不注册 |
| E2 依赖入 | common Result/Diagnostic/Value、宿主生命周期、文件/进程服务、现有 loader | 匹配 SDK 公共插件 API、官方 Steam 运行库；工具组件依赖官方 SteamCMD |
| E3 数据 | project/lock/plan 是 owning 配置；会话与任务 generation handle | 用户快照、会话代理、请求句柄；无 ECS 类型或持久 ECS Link |
| E4 事件 | 生命周期、进程退出、队列分发 | 状态、Overlay、请求完成；主线程固定阶段，不持锁回调 |
| E5 脚本 | 现有手动加载保持；新启动不要求用户手动接线 | §9 的拟议接口，VM 绑定不拥有进程 SDK |
| E6 工具协议 | 版本化命令服务与独立进程导出协议 | doctor、SteamPipe export/upload；首版不新增 MCP 家族 |

### 10.2 四轴选型

| 交换 | 基数 | 频率 | 关注者可知性 | 原子性 | 机制 |
| --- | --- | --- | --- | --- | --- |
| 宿主驱动生命周期 | 1:N 已选插件 | 启停低频、pump 高频 | 启动时已知 | 单阶段有序、启动失败逆序释放 | composition root 一次解析并注入类型化参与者 |
| 游戏使用 Steam | 多代理:1 session | 按业务调用 | 明确单 session | 单请求接纳 | generation-qualified proxy 解析后同步窄接口 |
| 平台通知脚本 | 1:N 订阅 | 异步突发 | 运行时未知 | 单条事件发布 | 复用 Subscription/事件机制，快照队列派发 |
| 工具导出文件 | 1:1 exporter | 人工/CI 低频 | 选定目标已知 | 候选整体提交 | 消费方导出接口 + 独立进程 prepare/verify/commit |

不是所有交换都经过 capability：启动组合在明确边界发现，pump 使用缓存类型化序列。若使用 provider lease，则复用 `common/CapabilityOwned.h`；不另建会话服务全局注册表。

## 11. 打包、验收与 Steam 发布

### 11.1 产物结构

```text
mygame-steam/
  content/windows/
    eve.exe
    game.eve
    runtime-plan.json
    plugins/steam/steam.dll
    steam_api64.dll
    <实际需要的 Release 运行库>
  scripts/
    app_build.vdf
    depot_windows.vdf
  evidence/
    export-receipt.json
    acceptance.log
```

仅 `content/windows` 映射到玩家 Depot。plugins 路径只是布局示意，以最终加载器搜索路径测试为准。Linux 需验证 `$ORIGIN`，macOS 需验证 `@loader_path`/rpath、应用包布局、签名与权限；不能把 Windows 拷贝规则直接推广过去。

生成运行计划定位插件相对安装根，启动不依赖当前工作目录。发布包不允许系统临时目录中的可变开发库替代已锁定产物。平台库可位于引擎批准的系统搜索目录，但来自 SDK 的 redistributable 要纳入明确文件图与摘要。

### 11.2 文件计划与事务

通用打包器执行：解析目标 → 计算游戏/插件闭包 → 校验源摘要 → 创建候选 → 复制运行库与生成配置 → 平台导出准备 → 静态校验 → 目标运行验收 → 复核候选摘要 → 原子替换最终目录。

平台工具只返回候选文件与启动设置，不直接覆盖最终目录。拒绝重名覆盖、目标路径越界及未声明原生依赖；平台配置由 codec 生成，不允许把 AppID/DepotID 当任意 VDF 文本拼接。原包在任何失败下保持可用；沿用现有包锁与 Windows 占用处理，不杀用户程序释放文件锁。

文件图是从项目、lock、包清单与导出器输出派生的证据，不成为第二份手写依赖目录。VDF 只能映射 content 子目录，不用通配符把 tools、证据、认证、头文件、Debug CRT、`.eve-*` 镜像、开发 `steam_appid.txt` 上传。

开发游戏归档也按允许的游戏资源/脚本输入构建，排除本机设置、lock 缓存、事务日志和凭据；不能先把整个项目递归压包再指望 Depot 排除能移除归档内部的敏感文件。

### 11.3 两层验收，防止“重启成功等于运行成功”

A 层离线可重复包验收复用现有 30 帧流程，验证真实候选二进制、游戏归档、插件加载和依赖。验收启动模式禁止发起 Steam 重启、上传、成就写入；使用真实 Steam adapter 的不可用会话路径，而非伪造 Ready。required 游戏的验收宿主可验证启动被正确阻止，并另运行明确标记的无业务副作用依赖探针；不能把它当已完成 30 帧游戏验收。

B 层平台验收从 Steam 测试分支安装最终内容并真实启动：验证 AppID、Steam 会话、30 帧及后续交互、Overlay、受控测试成就。required 模式只有完成 B 层才能标记平台验收通过；A 层 receipt 必须区分 `dependency-probe-passed`、`offline-game-passed` 和 `platform-unverified`。

验收模式由显式开发工具入口和子进程上下文传递，不写成可发布配置默认值，不作为 DRM 机制。最终玩家默认行为由发布计划决定；B 层必须验证该正常行为，防止只测试过旁路启动。

当前 `eve package` 只在可执行目标运行时的宿主完成自动验收。跨 OS/CPU 导出首版允许 prepare 结果，但标记未验收且禁止通过 `eve publish` 上传；转移候选到目标 runner 完成验收后才产生有效可发布回执。跨平台不能只靠“复制成功”交付。

### 11.4 SteamPipe 与外部副作用

导出器生成 AppBuild/Depot VDF 和后台设置说明：AppID、DepotID、OS、可执行路径、参数、工作目录、测试分支。Launch 配置仍需在 Steamworks 后台应用，不能声称本地 VDF 已配置远端启动项。AppID 只从项目配置投影，DepotID 来自目标配置。

上传命令验证 receipt、目标身份、内容摘要及验收状态，调用明确配置的 SteamCMD。无密码拼接到命令行、无凭据入日志；允许交互 Steam Guard 或本机已授权会话。工具版本与认证前提写入诊断。上传不得自动 SetLive 默认分支，正式上线仍是后续独立人工操作。

首轮 B 层必须先上传，故初次候选上传允许 A 层真实游戏验收通过，或 required 模式依赖探针通过，但上传目的只能是明确的未公开测试分支，receipt 标记 `platform-unverified`。后续“可发布平台验收通过”的标记只能由 B 层结果补全，不循环要求首次上传前已完成 Steam 安装。

本地候选发布可以回滚；Steam 已接收上传无法宣称本地原子回滚。上传断线或取消记录 OutcomeUnknown 与已知远端 BuildID，下一次先核查，不虚报失败即无远端变化。官方工具的外部结果保存为回执；认证、后台权限、网络不可用均是显式失败，不静默跳过测试。

### 11.5 Steam 运行库与存档

Windows x64 带 `steam_api64.dll`；Linux 带匹配的 `libsteam_api.so`；macOS 带匹配的 `libsteam_api.dylib`。`.lib`、完整 Steamworks SDK、SteamCMD 与开发用 `steam_appid.txt` 不随玩家包分发。开发模式的 AppID 提示文件写在隔离启动目录并清理，不修改发行目录。

Auto-Cloud 首版由插件生成配置指引与验证报告，用户在 Steamworks 后台配置。游戏保存至稳定用户可写目录，数据文件与机器图形配置分离。共享计算机不同 Steam 用户的路径隔离、跨 OS root override 和同名存档冲突都进入真实验收；不承诺导出器已自动配置 Steam Cloud。

### 11.6 更新体积与可复现性

保留 `game.eve`，先按规范化相对路径稳定排序、固定非业务 ZIP 元数据，并在同环境下验证重复构建业务内容摘要相同。全目录含验收日志等证据，不要求所有字节都相同；内容 identity 排除时间戳、日志、地址及临时路径。

实验至少记录：两次相同构建、更改一个小脚本、更换一个大资源后的归档差异及 Steam 实际补丁下载量。只有实测显示需要才设计资源分包/对齐，避免为 Steam 首版新增未经需求验证的归档格式。SteamPipe 本身支持差分，不能将单一归档直接等同于每次全量下载。

## 12. Toy 迁移与现有插件兼容

### 12.1 迁移前取证

取得 EVEngine-Toy 独立仓库，记录：配置真源、SDK 桥接、模块注册、导出命令、模板生成、认证和上传、云存储/排行榜状态、引擎版本耦合点、受支持设备和当前真实验收。迁移 PR 必须依据源码列出旧调用点，不能靠当前仓库的验证记录推测接口。

### 12.2 目标映射

| Toy 现有职责（待源码确认） | 新归属 |
| --- | --- |
| 单独导出器读取游戏并调用打包 | 同一 `eve package --target toy-webgpu` 入口下的 Toy 工具组件 |
| JS SDK 与 WASM 桥接 | Toy runtime/web 产物；明确异步宿主就绪状态 |
| 浏览器壳、挂载点、资源模板 | Toy 包拥有的版本化模板，由 exporter prepare 生成 |
| 应用身份与导出选项 | 项目配置内 Toy 命名空间，由 Toy codec 校验 |
| 登录、上传、提交审核 | `eve publish toy` 工具组件；不进入玩家运行时 |
| 云存储、排行榜等平台功能 | Toy 特有脚本接口与结果语义，继续使用官方 SDK |

Toy 的浏览器宿主可能异步 ready，通用生命周期允许 Starting 跨 tick，并有超时、取消与失败；Steam 通常同步初始化，不强迫实现相同底层 SDK 模型。Toy 无法承诺页面被关闭时异步提交完成，重要保存需在游戏运行期间显式消费完成。

预编译 Toy 运行时只能覆盖已声明的插件组合与构建配置。其他 Web 原生扩展组合需要匹配预编译变体，或显式进入源码构建流程；不能承诺任意插件都能在浏览器动态加载，也不能使用子进程协议作为浏览器运行时通道。

### 12.3 兼容策略

保持现有手动 `loadPlugin` 和 SSUI 工作方式。声明式项目插件是新推荐入口，但手动加载与声明加载共享 canonical 路径身份校验和同一 native loader，防止同一平台重复注册。

Toy 旧命令若有外部用户，只允许在旧独立工具内做明确有期限的迁移入口，内部调用唯一新导出实现；实际兼容窗口、owner、issue、调用点清单须在取得源码后的迁移 PR 中确定。本文不引入临时兼容代码或豁免。删除条件是旧例子、CI 和文档全部迁移并通过真实托管验证，不能长期保留双导出器。

## 13. 测试、证据与完成定义

### 13.1 共享契约与故障注入

| 层次 | 必须覆盖 | 通过证据 |
| --- | --- | --- |
| 配置/包解析 | 未知版本/字段、错误摘要、越界/符号链接、ABI/目标不符、闭包环与路径碰撞 | source-only 单测；失败不执行插件代码 |
| 安装事务 | 下载中断、多文件提交中断、缓存损坏、并发安装、崩溃恢复 | 上一完整项目可读或恢复完成，无混合锁定状态 |
| 生命周期 | 启动失败逆序清理、图形失败、重复 Init 防护、不同 AppID 冲突、重启请求 | 共享 session 契约 + 真实宿主 composition test |
| 线程与事件 | 暂停仍 pump、多 VM 只 pump 一次、自取消/重入、队列满、迟到回调 | 假时钟与主线程断言；终态不丢且至多一次 |
| 热重载与退出 | 软重载旧 epoch、二进制重载拒绝、两种销毁顺序、带任务退出 | stale handle、无旧 VM 调用、无重复 session |
| Steam 请求 | 缓存未就绪、无效 ID/类型、批次归因、SDK 本地失败、超时/结果未知 | adapter contract + SDK smoke；不凭 mock 宣称真实平台成功 |
| 导出事务 | 依赖缺失、目标不可运行、占用、工具崩溃/超时、验收失败 | 原包保留，候选未发布；receipt 准确标记 |
| 发布 | 凭据缺失、认证失败、上传中断、摘要变更、错误目标 | 不改变默认分支，远端未知状态有回执 |
| 用户体验 | 从空游戏安装插件到目标运行；无 C++ 工具链 | 纯 SDK 消费者测试和独立用户步骤复现 |

Steam 与 Toy 共享生命周期、配置、导出协议和失败语义测试套件；平台特性使用各自测试。fake provider 是故障注入工具，不计作第二个真实 consumer。

### 13.2 可选性与裁剪矩阵

- L1：普通引擎/SDK 构建无需 Steamworks 头文件、Toy SDK 或上传工具。
- L2：链接产物无 Steam/Toy 符号硬依赖；以真实 trimmed build 或符号表证明，不以 include 图代替。
- L3：普通目标不注册平台 session；声明式目标仅启动所选闭包。
- L4：无插件普通游戏、插件安装但外部服务缺席、真实服务存在三种情况均有可观察测试。

Steam required/optional、损坏插件、正常离线 Ready 会话、初始化失败必须分别验证。Windows Debug 开发与 Release 发布分开；Linux/macOS 只有对应 runner、动态库搜索路径和真实运行通过才进入支持表。

### 13.3 平台证据

Steam：真实 AppID 的测试分支安装、客户端正常启动/退出、身份匹配、受控测试成就最终结果、Overlay、更新下载量和卸载重装。开发用 480 不能代替自有 AppID 验收。Steam Deck/Proton 是后续独立实机验收项。

Toy：复用真实引擎运行时与官方 SDK；本地浏览器、真实托管预览、B站 App WebView 分层报告。未验证的登录态云存储/排行榜不得因画面可运行就标记通过。可视证据使用引擎截图；浏览器或桌面截图不能替代渲染正确性证据。

Auto-Cloud：两台设备上传/下载、不同用户隔离、冲突与跨 OS 配置；后台变更需有实际配置证据。

### 13.4 实施门禁

实施公共协议变更时同步更新 loader、所有 backend/consumer、SDK 安装规则、脚本 bindings、示例与文档；不提交中间破坏构建的接口状态。运行 `make check`，相关宿主 `make build/<plat>-debug`、按域测试、Release SDK 消费者/包验收及 trimmed profile。Windows SHARED 导出宏与 OBJECT 发布路线均需链接验证；平台全量用 CI。

新增示例遵循仓库 `main.nut`、`config.nut`、README 和 smoke 约束；无 Steam 客户端的 CI 示例显式使用 optional 并验证不可用状态，真实 Steam 验证在具备账号的受控 runner 执行。无法执行外部验证时报告未验证，不把它静默跳过后计为平台完成。

## 14. 实施里程碑与依赖顺序

| 阶段 | 写集/交付 | 退出条件 |
| --- | --- | --- |
| P0 设计批准与原型取证 | 审定本文；取得 Toy 源码；核对 Steam 分发协议与可用 SDK；定位真实启动阶段 | §16 决策确认，平台发布产物可合法提供，入口可实现 |
| P1 项目与插件产物 | schema/codec、解析与 lock、离线安装、兼容校验、doctor | 安装事务与无插件旧项目回归通过 |
| P2 生命周期接入 | loader 两阶段、会话 coordinator、VM proxy、pump 与退出 | 真实引擎 composition、失败注入、软重载与裁剪测试通过 |
| P3 Steam Windows 首版 | 官方 SDK adapter、身份/成就/统计/Overlay、匹配预编译包 | 纯脚本用户无需 C++；真实客户端和业务终态验证 |
| P4 完整发布链 | 依赖文件图、Steam exporter、VDF、两层验收、独立上传 | 测试分支安装、正常启动和更新证据齐全 |
| P5 Toy 迁移与契约收敛 | 独立仓库迁移、Web 静态适配、官方上传工具接线 | 第二真实平台完成共享契约和托管验证，消除旧导出真源 |
| P6 扩平台 | Linux、macOS、Deck/Proton 和编辑器入口 | 各平台独立验收，不影响已支持目标 |

通用协议在 P1–P4 为实验状态，P5 后冻结首个稳定版本。每个 PR 可独立构建，跨仓库改动用已发布兼容版本/精确 revision 接线；不让一个仓库的默认分支依赖另一个未发布接口。

## 15. 风险与替代方案

| 风险/选择 | 处理与决策依据 |
| --- | --- |
| C++ ABI 与引擎 revision 强耦合 | 首版精确匹配，缓存按目标 tuple 分离；稳定 C ABI 留到有真实跨版本需求再设计 |
| 早期注册当前依赖 VM | 必须同一 loader 两阶段接入；不能在脚本加载后假装完成 preGraphics 集成 |
| 大而全的插件管理器 | 先只服务 Steam/Toy；无依赖求解市场、任意 hook 脚本、通用平台业务根类 |
| Steam 本地缓存/远端结果不同 | 明确批次与确认层级，不保证分布式回滚；API 不提供未经证明的重试 |
| Toy 迁移面未知 | 先取证，再提交迁移清单；现有托管记录不等于移动端全覆盖 |
| 动态库加载目录不可写 | 当前 loader 使用旁路镜像；实施需验证只读安装目录。发行平台插件采用明确的无热替换加载模式，不能要求玩家目录可写 |
| required Steam 与离线包验收冲突 | §11.3 分层报告；真实 Steam 安装验证为最后证据 |
| 预编译包组合爆炸 | 支持矩阵显式、缓存精确；Web 特殊组合可进入显式源码构建，不自动承诺全部组合 |

不采用“只提供手动 DLL 加载示例”，因为无法解决依赖复制与生命周期；不采用“把所有平台内置到引擎”，因为增加发布依赖并破坏独立维护；不采用“统一所有平台业务 API”，因为缺少语义等价证据。

## 16. 待用户审定的决策

推荐整体批准下面 D1–D8；如有异议，可直接按编号评论。批准设计不等于授权上传、商店发布或接受第三方协议。

| 编号 | 建议决策 | 影响 |
| --- | --- | --- |
| D1 | Steam 独立插件；引擎只提供通用机制，P5 Toy 接入后才稳定协议 | 避免厂商业务进入核心，也避免单平台抽象过早冻结 |
| D2 | 新增 `eve-project.json` 与 `eve-plugins.lock`，不把插件声明写入 `config.nut` | 可以启动前解析、无脚本执行导出；增加两个明确用途的项目文件 |
| D3 | 普通用户以匹配 SDK 的预编译插件为主，首版精确 ABI 匹配 | 使用简单；维护者承担目标矩阵构建与发行责任 |
| D4 | Steam 进程会话唯一，脚本软重载保留；二进制更新要求重启 | 优先生命周期正确性；不提供 Steam 插件进程内热替换 |
| D5 | 可选仅指外部服务缺席；损坏/不匹配插件始终失败 | 错误不会被隐藏；普通版通过目标显式排除 Steam |
| D6 | Steam Windows x64 Release 首发，身份/成就/统计/Overlay，云存档先 Auto-Cloud | 首版可完成发布闭环；其他业务按真实游戏需求加入 |
| D7 | 导出、上传、正式上线分离；首次仅上传测试分支，后台设置有明确人工步骤 | 清楚表达外部副作用与验收边界 |
| D8 | Toy 必须迁移到同一用户入口并消除旧导出真源，迁移写集在源码审查后确定 | Steam 成为样板，也真正改善已有平台插件体验 |

## 17. 架构规则适用与本次交付

适用：唯一 owner、短根/组合、公共 Result、句柄代次、线程与回调、持久 schema/迁移、optional present/absent、共享契约、六面边界、四轴选型、成本与裁剪证据要求。本文分别在 §4–§13 给出设计约束。无新增 ECS System 或玩法继承，因此不引入 ECS View/read/write/structural mutation 合约。

本次是文档交付，未变更公共 API、持久文件实现、模块 manifest 或第三方源码。所有实施验证均是验收要求，不标记为已经通过；文档检查结果在交付消息报告。没有申请或使用架构例外。

## 18. 依据与参考

### 仓库依据

- [重构代码质量与系统完整性规范](../../重构代码质量与系统完整性规范.md)
- [领域短根继承与跨域组合架构](../../领域短根继承与跨域组合架构.md)
- [Result 检查与不得丢弃返回值规范](../../Result检查与不得丢弃返回值规范.md)
- [模块接口契约与机制选型规范](../../模块接口契约与机制选型规范.md)
- [模块边界审查清单](../../模块边界审查清单.md)
- [架构整合清单](../../2026-08-26-architecture-consolidation-checklist.md)
- [Toy 真实运行与托管验证记录](../../validation/2026-10-30-toy-webgpu-runtime.md)
- [现有原生插件用户文档](../../../usr/modules/plugins.md)
- [SSUI 插件实践](../../../../plugins/ssui-generation/README.md)

### Steam 官方资料（2026-11-12 查阅）

- [Steamworks SDK](https://partner.steamgames.com/doc/sdk)：运行 API 集成与上传工具用途；上架不要求接入游戏 API。
- [Steamworks API Overview](https://partner.steamgames.com/doc/sdk/api)：初始化、重启、关闭、开发 AppID 提示及各平台 redistributable。
- [steam_api.h](https://partner.steamgames.com/doc/api/steam_api)：回调分发与线程语义。
- [Uploading to Steam](https://partner.steamgames.com/doc/sdk/uploading)：Depot、VDF、SteamCMD、构建账户、差分与资源打包建议。
- [Stats and Achievements](https://partner.steamgames.com/doc/features/achievements)：成就、统计与缓存/提交流程；实现以锁定 SDK 的实际契约为准。
- [Steam Cloud](https://partner.steamgames.com/doc/features/cloud)：Auto-Cloud、路径与跨平台设置。
- [Steam Overlay](https://partner.steamgames.com/doc/features/overlay)：支持的渲染 API、调试启动和平台要求。

上述文档支持平台事实，不代表 Valve 推荐本文的 EVEngine 插件架构。架构与用户体验方案属于本设计提出的工程选择。
