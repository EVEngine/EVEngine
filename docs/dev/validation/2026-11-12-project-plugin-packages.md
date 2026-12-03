# 项目级插件包管理实施记录

日期：2026-11-12  
设计：[平台插件接入与发布设计](../superpowers/specs/2026-11-12-platform-plugins-steam-toy-design.md)  
状态：P1 历史阶段记录；运行限制已由 [P2 原生运行实施记录](2026-11-12-project-plugin-runtime.md) 接续解除。下文保留当时范围和验证结果。

## 已实现

- 新增 `eve plugin add --from <解包目录>`、`configure <id> --config <完整配置文件>`、`doctor`；均支持明确的 `--project`、`--sdk`。
- `eve-project.json` 和 `eve-plugins.lock` v1 严格解析、未知字段/版本拒绝、目标插件引用校验；配置由包提供的版本化小型配置契约校验。
- SDK 安装生成 `share/eve/PLUGIN_SDK.json`。兼容身份包含 SDK 的已安装二进制、公共头、动态依赖与 OS/CPU/configuration；相同语义版本不代表兼容。
- 本地显式可信包安装：摘要、SDK tuple、文件清单与配置验证；拒绝链接、路径越界、大小写冲突、Windows 保留名、未声明文件和超限包。
- 内容寻址的项目本机缓存、OS 文件锁、成对元数据更新日志与恢复；失败不发布新旧混合的项目声明与锁文件。
- SDK 提供 `eve_package_plugin()`；现有 `examples/native-plugin` 增加显式可选包生成目标，手动加载方式不变。
- `doctor` 明确报告 `runtime: not-initialized`，不执行插件入口或初始化外部服务。
- `run`、`package` 在启动/打包前检查项目声明；声明式平台生命周期尚未交付时，非空插件声明返回 Unsupported，不静默忽略平台集成。
- 游戏归档排除本机 `.eve/`、项目声明与锁文件，继续接受引擎生成的 `.eve/script-modules.manifest`；按相对路径稳定排序。

## 本批明确未完成的设计项

P1 仍缺远程受信任发行索引、ZIP 安装、多目标/多版本锁定与交互配置向导。
当前每个项目内同一个插件只锁定一个 SDK tuple；不宣称已完成整个 P1。

P2 生命周期（早期注册/后期绑定、进程会话、主线程 pump、VM epoch 与退出）尚未实施。
Steam 官方 SDK adapter、成就/统计业务 API、SteamPipe exporter/publish，以及 Toy 迁移尚未实施。
没有真实 Steam/Toy provider，因此通用协议仍处于实验状态，不冻结为稳定平台插件 ABI。

本地尚未找到 Steamworks SDK；已请求用户提供路径。随后通过 GitHub 连接取得了
EVEngine/EVEngine-Toy 的源码取证，见文末，Toy 仓库位置不再是缺失信息。
没有使用模拟平台服务代替真实平台完成度，也没有上传内容、配置 Steam 后台或接受第三方协议。

## 验证

### 原生逻辑与文件事务

`test/integration/plugin-project/cmdline_plugin_project_tests.cpp`：15 个 zeroerr case、75 个断言全部通过。
本机通过临时独立 CMake harness 编译仓库真实 `Value/Json/Status/Diagnostic/Result/Sha256/PluginProject`
及本次测试源，启用 ASan/UBSan；没有替代 Result、JSON 或断言实现。测试属于 platform-file 集成层，
已通过仓库自动发现和领域归属检查。临时 harness 不是新增仓库构建入口。

覆盖配置类型/范围/枚举、SDK 身份/架构、不变元数据、文件损坏、链接、越界、大小写冲突、
中断恢复、损坏日志不部分恢复、大日志恢复、旧项目、运行 admission 和归档缓存排除/确定性。

AppleClang 21 对现有 `Value::~Value()` 声明/定义的 exception specification 给出警告；临时 harness
仅将该既有警告从 Werror 降回 warning，保留其他 Werror，未更改现有实现或第三方来源。

### SDK 工具测试

- `test_plugin_sdk_identity.py`：5 项，覆盖重复生成、SDK 移动、内容/目标变化及根 Makefile 使用的相对安装前缀。
- `test_plugin_package.py`：2 项，实际编译共享库、生成包、验证摘要/文件集/幂等，拒绝 Debug 与 Release 混配。
- `test_sdk_release_architectures.py`：8 项通过；原有安装夹具补齐新增安装脚本，并检查实际生成的身份文件。

### 真实宿主与 SDK 消费者

执行仓库标准命令：

```sh
make sdk/macosx-debug JOBS=4 \
  CMAKE_EXTRA_ARGS='-DEVENGINE_PROFILE=minimal -DEVENGINE_MODULE_font=ON -DBUILD_TESTING=OFF -DEVENGINE_THIRD_PARTY_BINARY_DIR= -DEVENGINE_THIRD_PARTY_MODE=PREBUILT'
```

匹配当前 pin 的官方 prebuilt 依赖下载后完成真实宿主编译、链接与 SDK 安装。
本机原有依赖树属于旧 aggregate，已被构建系统正确拒绝，未绕过版本校验。
`minimal` 单独构建出现现有 Font 符号缺失，使用已有 Toy 验证采用的 `minimal + font` 组合完成验证；
未改动 manifest 来掩盖 profile 问题。

使用生成的 SDK 构建 `examples/native-plugin` 的 `hello_plugin_package`，通过 SDK 内真实 `eve`
验证 add → doctor → configure → run/package 明确拒绝未交付的生命周期 → 篡改缓存后 doctor 失败。
这证明包 producer、命令、配置、锁与消费者相互接通，不证明插件自动运行或 Steam 可用。

本机详细日志位于 `/tmp/eve-plugin-cli-smoke.json`、`/tmp/eve-platform-sdk-final.log`；这些不是发行包内容。

### 源码门禁

已运行标准 `make check`，工具安装在临时 venv；使用 `TMPDIR=/private/tmp` 消除 macOS `/var` 与
`/private/var` 别名造成的既有路径断言失败，并补齐门禁所需 NumPy。最终 `make check` 已通过（base=`origin/dev`），包括改动行格式、架构、分层、测试目录和脚本检查。
未引入检查跳过或预算豁免。

## 本批 module-interface 与架构适用性

| 面 | 本批实际边界 |
| --- | --- |
| E1 能力出 | 无新增 provider；包管理不注册外部平台服务 |
| E2 依赖入 | cmdline 既有 common Result/Value/Diagnostic、SHA256；CLI11；OS 文件锁；无 Steam/Toy 链接依赖 |
| E3 数据 | owning SdkIdentity/Value；版本化项目、lock、包、配置契约和事务日志；无 ECS Link |
| E4 事件 | 无用户 callback；安装恢复同步持项目锁，不执行未知代码 |
| E5 脚本 | 无新增脚本绑定；沿用现有游戏脚本入口 |
| E6 工具 | plugin add/configure/doctor；无新增 MCP 家族 |

遵守单一 owner、结构化 Result、严格 schema、事务恢复与无反向 include。
本批无 ECS System、仿真时间/RNG 或平台回调调度，因此相关运行时合约暂不适用。
L2 证据是 `minimal + font` 的真实宿主链接：该配置不启用 `plugins` runtime 模块，也不链接 Steam/Toy；
包管理命令仍可运行。不得据此推导尚未实现的 Steam provider 的 optional 裁剪已通过。

没有修改第三方源码或依赖 revision，没有新增手抄架构 JSON catalogue，没有使用架构例外。

## Toy 独立仓库取证补充

通过 GitHub 连接读取 [EVEngine/EVEngine-Toy](https://github.com/EVEngine/EVEngine-Toy)，
固定审查 revision `f164559baa8e7377a5459da4c83baf4d2059d749`。未修改远端仓库。

- `lib/build.mjs`：独立 Node 导出器要求 game/engine/emsdk/build/output/cmake；生成源码快照，
  调用实际 `eve zip`，再通过 Emscripten 构建宿主。用户配置工具链与工程路径的负担是源码确认的事实。
- `cmake/AttachToEngine.cmake`：通过 `CMAKE_PROJECT_INCLUDE` 和 deferred 调用向原 `eve`
  静态附加 `ToyPlugin.cpp`、JS bridge 与 shell；并调整线程链接参数。迁移需提供正式 Web 构建扩展入口，
  不能只把桌面动态库包格式直接用于 Web。
- `src/ToyPlugin.cpp`：`begin/poll/cancel` 已使用 common Result 与 Value；浏览器调用 JS bridge，
  桌面明确 Unsupported。`poll` 取回终态即消费 token，不等于本文拟议 Steam operation 的可重复状态查询；
  通用机制不能擅自改变已有 Toy 业务语义。
- `lib/official.mjs`：已使用官方 Toy CLI 的 `--help-json` 检查参数，并区分 preview 与提交审核。
  新 publish adapter 应复用这一路径，不重造官方上传协议。

因此迁移重点是把工具链/目标配置收敛进项目与本机设置、提供 Web 产物/构建扩展契约、
统一导出与诊断入口，并补齐 VM 重载和请求生命周期。现有 Result、官方 SDK bridge、
实际引擎打包与官方 CLI 路径应该保留。源码审查补充不等于已经完成迁移或 Web 实机验收。
