# Steam 原生插件实施与验证

日期：2026-11-13。依据：[已批准的平台插件设计](../superpowers/specs/2026-11-12-platform-plugins-steam-toy-design.md)。
用户已提供 Steamworks SDK 1.65；当前没有自己的 AppID。状态：**运行插件与离线验证已交付，P3 真实平台退出条件及 P4 完整发布链尚未完成**。

## 实现边界

- `plugins/steam` 是独立 SDK 消费者，不把 Steam 依赖加入引擎模块列表。插件只导出注册入口及 session 工厂，SDK 初始化只发生在 start。
- 使用真实 `SteamAPI_InitEx/RunCallbacks/Shutdown`，校验 AppID，提供显式 restart 策略。开发提示文件只在隔离临时启动目录创建，初始化后恢复 cwd 并清理；release 正常启动拒绝 cwd 的提示文件。
- acceptance 明确返回 Unavailable，未调用初始化/重启/写入 API。optional 可执行真实游戏；required 被阻止，不冒充已验收。
- 主机独占 session，session 唯一拥有 Core。VM 所有的代理只持 weak lifetime 和 host epoch；Core 不保存 Runtime/VM 裸指针。VM 解绑撤销操作与所有 listener 根，迟到完成不调用旧 VM。
- `eve.Steam()`、state/user/achievement、成就与强类型绝对统计 setter、轮询/取消/释放操作、Overlay 请求与订阅全部使用统一 Result/Squirrel 投影。订阅复用 common Observer/Subscription，不建立 Promise 或 provider registry。
- 操作使用 RuntimeHandle 代际槽，最多 128 个（含未释放终态）。排队、SDK 本地缓存变更、StoreStats 接纳、UserStatsStored 确认分阶段；同批次回执确认应用级提交，非每个 setter 的独立远端确认。
- 每次只有一批在途，迟到回调不能提前确认下一批；30 秒已发送请求超时记为 OutcomeUnknown，不自动重试，取消只撤销本地等待。SDK 1.65 已移除 RequestCurrentStats；缓存不可读不伪造默认值，缓存归因失败后经进程重启及官方启动同步重建。
- SDK 回调只复制通知；后续主线程派发一次最新 Overlay 状态，并报告合并数。全会话至多 128 个 listener，单次派发至多 128 次，回调可取消/新增，异常可见。停机不隐式 StoreStats。
- `RUNTIME_FILES` 扩展现有包生成器，将明确的相邻运行库纳入原有 files 摘要图；无另一份依赖目录。官方 Steam 包只含插件和目标 redistributable，排除头文件/import library/完整 SDK。
- macOS `@loader_path`、Linux `$ORIGIN`、Windows 明确加载目录；不依赖开发 SDK 的绝对运行库路径。归档器排除根目录 steam_appid.txt，避免开发提示藏进 game.eve。
- VM attach 安装绑定前检查已有槽；两个集成不能覆盖同一 Steam 代理入口，冲突会回滚并退出。

## 实际构建和证据

Steamworks 1.65 安装在本机被 Git 忽略的 `.local-debug/steamworks/1.65/sdk`。
输入 ZIP SHA-256：`8c42792e09100988e31e3dc069de2eb1bc60702a0445bb37298ba0c54067c202`。
校验 ZIP CRC、C++20 官方头、macOS universal 运行库（x86_64/arm64）后使用该 SDK 编译，未修改 SDK 源码或头文件。

构建宿主为 macOS arm64；实际 EVEngine Debug SDK 使用 minimal+font profile，plugins 脚本模块关闭。
SDK identity：`733b305d1a1e8a1a9fdd2e1e367500835d8eccaf3e535bdf0c2807265eb96ef9`。
`make sdk/macosx-debug JOBS=4 CMAKE_EXTRA_ARGS='-DEVENGINE_PROFILE=minimal -DEVENGINE_MODULE_font=ON -DBUILD_TESTING=OFF -DEVENGINE_THIRD_PARTY_BINARY_DIR= -DEVENGINE_THIRD_PARTY_MODE=PREBUILT'` 成功。
插件在第三方头作为 SYSTEM 的前提下以 `-Wall -Wextra -Werror` 编译成功。
本机可安装产物为 `build/steam-plugin-debug/steam-package/Debug`，玩家/游戏作者只需 plugin add，不必重新编译 C++。

### 领域及文件协议测试

- `plugins/steam/tests/SteamCoreTests.cpp`：15 个 zeroerr case、72 个断言，经 ASan/UBSan，独立 CTest 进程全部通过。
  测试使用可控 SDK seam 和注入单调时钟；覆盖批次串行化、延迟确认、缓存失效、取消/释放、容量、过期/外来 VM、根释放、通知重入和时钟倒退。
- 实际二进制注册列表通过 `scripts/check_test_case_names.py --root plugins/steam/tests --binary build/steam-plugin-debug/tests/steam_tests` 交叉核对；没有零用例成功。
- 项目插件源测试 24 case、127 assertions 通过 ASan/UBSan；在原有 ZIP 排除用例内加入开发 AppID 文件验证。
- `scripts/tests/test_plugin_package.py` 5 tests 通过：真实共享库、匹配 configuration、运行依赖复制/摘要更新、文件名冲突、目录依赖拒绝。
- `TMPDIR=/private/tmp PATH=/tmp/eve-platform-tools/bin:$PATH make check` 通过；包括源质量、架构、分层、脚本测试、格式及测试目录规则。

### 真实 SDK 和生产脚本绑定

复现命令见 [Steam 插件说明](../../../plugins/steam/README.md)。本机执行：

```sh
python3 scripts/verify_steam_plugin.py --sdk dist/eve-sdk/macosx-debug \
  --steamworks-sdk .local-debug/steamworks/1.65/sdk --work /tmp/eve-steam-runtime-final
```

最终完整流程通过，逐步日志及 `eve.steam.validation` v1 回执位于该本机临时目录。
官方运行库 SHA-256：`a37faf19675b943a3c9717d25d9a881f5addb7f0ee728e03de7aac143ba759d2`。
该验证包的 adapter SHA-256：`e990047517225763f3ae62c6674929a61c154a4bfb60d0fe6ed7297b423de1cb`。
Debug 路径信息可导致不同构建目录的插件字节不同；不把该摘要推广为可复现发行构建证明。

- 真实 InitEx 返回 generic failure；官方日志提示未找到运行中的 Steam 和客户端安装目录。
  程序保持 `steam.initialization_failed`，没有猜成更精确的枚举原因。
- 游戏可读取 unavailable 状态，拒绝业务写入；完成脚本软重载和退出顺序断言。没有假造 Ready。
- 正式配置的 required 离线启动在创建游戏 VM 前退出 5，并保留 adapter 诊断。
- optional/release 的真实候选完成 30 帧验收，状态明确为 steam.acceptance_offline；没有重启请求或远端写入。
- 实际移动后的 player 从只读插件目录正常启动，加载相邻官方库；游戏归档不含开发 AppID 文件。
- 修改相邻官方运行库后，即便 optional 也在加载前被 canonical validator 拒绝。
- 专门的 steam-contract-fixture 使用**生产 Core 和绑定源码**、明确的 test-only backend，在真实 VM 验证不透明 Operation、统一终态 Result、取消/释放、int32 边界及 Overlay 订阅。
  这是绑定契约证据，不是真实 Steam 服务证据；它不链接进正式 steam 包。
- 安装两个试图绑定相同 Steam VM 槽的集成，验证 attach 冲突、反向清理及失败退出。
- 图形验证使用本机 SDL 显示访问，未用桌面截图宣称渲染正确性。

## 架构规则适用与取证

公共 API 使用 Doxygen、nodiscard Result、强状态枚举、拥有型快照和 opaque 句柄；
根由 session/VM 分别拥有，销毁顺序、线程和回调重入都明确。Core 的热点源声明 eve-hot-path，pump 使用已解析 backend，无逐帧字符串服务发现。
唯一 SDK 指针缓存局限于官方 adapter，并在 InitEx 到 Shutdown 的第三方 ABI 生命周期内有效；从不跨入 VM/任务。
平台时间在构造时注入，I/O 显式非确定性，无 ECS、跨域 Link、业务 RNG 或 replay 隐式联网。
持久 config 复用版本化项目协议，严格 schema/unknown-field 策略；没有新增架构 JSON 或脚本 Result 变体。
六面边界和四轴选型落实在插件 README 及源码，沿用已废除 JSON catalogue 后的代码事实源。
minimal+font 编译/链接和插件状态/脚本断言提供该 profile 的 L1/L2/L3/L4 证据；不声称完整引擎任意裁剪成立。
provider 不可用与存在（领域及 VM fixture）均覆盖，真实 Ready/业务后台路径仍明确未验收。
未修改第三方来源、未加补丁、未新增软跳过或债务豁免；没有规则例外。

## 尚未完成的设计退出条件

用户当前没有自己的 AppID，本机也未完成可用 Steam 客户端会话。因此真实用户会话、成就/统计远端确认、
Overlay 显示、Steam 测试分支安装及更新下载量不可验证；没有用 mock 或离线模式替代这些结果。
Windows x64/Linux 构建与运行、Release SDK、macOS 签名/正式 app bundle 均未在本机验证；当前证据仅为 arm64 Debug。

SteamPipe exporter/VDF、独立上传命令、后台启动项与 Auto-Cloud 指引、完整两层发布回执仍属于 P4；
没有执行上传、设置分支或上线。动态 Steam API 尚未纳入宿主离线生成的 Binding Contract 索引。
Toy 迁移与通用协议冻结仍按后续里程碑进行，本次不宣称整个设计或 Steam 发布支持已完成。

## 2026-12-03：Windows SDK 友元声明链接属性修复

PR #833 的 win32 ARM64 Release SDK 在提交 `c9f90d73a` 编译失败：
`PluginProject.h` 中 prepareRuntimePlugins 的首次 friend 声明没有导出宏，后续命名空间声明却带 dllexport，
触发 MSVC C2375（different linkage），并引起 Package.cpp 的连锁错误。
修复给 friend 声明补上同一个 EVENGINE_API_FOUNDATION，与仓库 ResourceAccount.h 的现有模式一致；
没有放宽 RuntimePluginPlan 的私有构造、改变布局或另建构造入口。

本机以实际 common/Export.h 加最小声明探针，使用 Clang Windows MSVC ABI 前端验证 ARM64/x64，
分别覆盖 OBJECT、Foundation export、Foundation import 和 plugin import：旧声明 8 组全部失败，修复后 8 组全部通过。
这证明链接属性声明问题被修正，不替代真实 MSVC 的完整 SDK 构建。
同时重新编译真实仓库的项目插件源测试，24 个独立进程、127 条断言经 ASan/UBSan 全部通过；完整 make check 通过。
Windows 的最终构建结果由推送后的 PR CI 验证。

## 2026-12-04：Windows 原生路径字符类型修复

提交 `4a9c966da` 的 Windows x64/ARM64 SDK 均在 PluginProject.cpp 的安装目录边界检查处报 C2676。
两条任务使用同一 PR merge revision `e97c7ed9a`，包含该 head；前一轮的友元声明错误未再出现。
原因是 Windows 的 filesystem::path::preferred_separator 为 wchar_t，而旧代码把它拼接到 path::string() 的 std::string。
修复使用 source.native()/destination.native()，使路径内容和分隔符始终使用同一种原生字符类型；不改公开 API 或持久格式。

新增安装边界用例，验证拒绝安装目录自身/子目录、允许名称前缀相同的兄弟目录，以及拒绝时保留项目/lock 和源文件。
真实仓库源测试经 ASan/UBSan，25 个独立进程、138 条断言全部通过；完整 make check 通过。
Windows 完整 SDK 构建仍由推送后的真实 MSVC CI 验证，本机 macOS 测试不算作 Windows 构建通过。

## 2026-12-04：Linux GCC 借用参数与整数类型修复

确认 PR head `26aba136a` 的两条 Windows SDK 已通过；当前普通 Linux/ASan 构建在 CI 和 Release preview 中出现相同的两类编译失败：
GCC 13.3 将 required 的临时 std::string 字段名/诊断路径视作潜在返回引用来源，触发 dangling-reference；
测试里的 4294967295LL 在 Linux LP64 下不等同于 std::int64_t，导致 Value 构造重载歧义。

在本机缓存的 Linux GCC 13.4 容器中逐一复现旧代码的两类错误。
required 实际只返回输入 Value 的子节点，现将同步使用的 key/path 表达为按值 string_view，明确返回借用不来自这些临时文本。
没有关闭告警、复制整棵 Value 或更改公开 API。测试常量改为显式 std::int64_t，未扩展公共 Value 构造重载。

修复后的实际 PluginProject.cpp 经 -O2 -Werror=dangling-reference 编译检查通过，原失败的集成测试文件编译通过。
容器只读挂载仓库源码、不联网；使用真实 common/zeroerr/插件源码编译后，25 个独立进程、138 条断言在 Linux GCC ASan/UBSan 下通过。
执行设置与现有 ci.yml 相同：ASAN_OPTIONS=detect_leaks=0:halt_on_error=1、UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1；
不将结果算作 LeakSanitizer 验证。完整 make check 也通过；完整 Linux 引擎构建结果仍以修复后的 CI 为准。

## 2026-12-04：Android 消费者工具链环境隔离

Release preview 47206010648 的九个 SDK 构建均通过。Linux 消费者在 lintVitalAnalyzeRelease
报出 25.0.5.1，日志显示实际启动 runner 的 /usr/share/gradle-9.9.3/bin/gradle，
而非 eve get 刚下载的 Gradle 8.5；其余两个失败检查是消费者失败导致的汇总阻断。
源码确认 eve get 复用已有 JAVA_HOME，eve build 也优先采用已有 GRADLE_HOME；
因此消费者测试继承了宿主工具链，而没有验证安装工具链的路径。Java 版本兼容性是该 lint 错误的判断依据。

在三个宿主共用的消费者脚本中，于 get/build 前清除 JAVA_HOME 和 GRADLE_HOME，
由 eve get 安装 JDK 17，并让 eve build 从 eve-android.env 读取安装后的工具链。
保留工具链目录缓存、Release lint 和后续运行门禁，不改变用户命令的环境覆盖语义。
增加工具链隔离顺序契约检查；9 项移动 SDK 门禁测试、bash -n、git diff --check 通过。
完整 make check 通过（base=origin/dev）。
完整 APK lint、打包和模拟器验收仍需推送后的 CI 确认；本次没有公开 API、模块边界或持久格式变更。
