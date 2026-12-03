# Steam 平台插件（实验版）

**这篇解决什么：** 为 EVEngine 游戏安装 Steam 集成，自动启动、泵送及清理 Steamworks，
从 EveScript 查询用户、排队成就/统计操作和使用 Overlay。推荐项目插件入口，游戏无需手动加载动态库或调用每帧 SDK 回调。
插件要求匹配的 EVEngine 桌面 SDK 和官方 Steamworks SDK **1.65**；ABI 按 SDK 精确锁定。
当前已在 macOS arm64 构建和完成离线游戏验收，Windows/Linux 构建路径仍待各自宿主验证。

## 构建与安装

插件维护者构建一次。拿到匹配的预编译插件包后，游戏作者只需最后两条命令：

```sh
cmake -S plugins/steam -B build/steam-plugin-debug \
  -DEVEngine_DIR=/absolute/path/to/eve-sdk/cmake \
  -DSTEAMWORKS_SDK=/absolute/path/to/steamworks/sdk \
  -DCMAKE_BUILD_TYPE=Debug
cmake --build build/steam-plugin-debug --config Debug --target steam_package
/absolute/path/to/eve-sdk/bin/eve plugin add --project /path/to/game \
  --from build/steam-plugin-debug/steam-package/Debug
/absolute/path/to/eve-sdk/bin/eve run /path/to/game
```

SDK 的 configuration 必须相同；Release 包使用 Release 引擎 SDK，不可只修改上面的构建类型。
SDK 根包含 `public/steam/steam_api.h` 和 `redistributable_bin`。不把完整 SDK、头文件、import library 或 SteamCMD 加入玩家包。
`steam_package` 的文件清单仅含插件及对应官方运行库，并记录每个文件的 SHA-256。
运行库与插件相邻，macOS 使用 `@loader_path`，Linux 使用 `$ORIGIN`，Windows 使用加载器明确的 DLL 目录搜索。
原生插件按进程驻留，不支持通过手动 reload 替换 Steam 会话。

默认配置是开发用的 AppID 480、optional、development、never restart。
没有正式 AppID 时可以先验证编译、插件加载和离线游戏；480 不能充当自己的正式发布应用。
正常启动会尝试官方 `SteamAPI_InitEx`，SDK 返回不可用时报告真实诊断，不猜测失败原因。

## 配置与打包

创建自己的配置文件，通过现有命令验证后提交到项目：

```json
{
  "schema": "eve.steam.config",
  "version": 1,
  "appId": 480,
  "availability": "optional",
  "mode": "development",
  "restart": "never"
}
```

```sh
eve plugin configure steam --project /path/to/game --config /path/to/steam-config.json
eve plugin doctor --project /path/to/game
eve package /path/to/game --sdk /path/to/eve-sdk -o /path/to/player
```

`availability` 为 optional/required；它只控制**外部服务不可用**时是否允许游戏继续，
不允许忽略损坏的包、错误 SDK、错误配置或失败的生命周期。
`mode` 为 development/release。development 在隔离临时启动目录生成 AppID 提示文件，初始化后恢复工作目录并清理；
不会改写游戏目录。release 不生成提示文件，拒绝正常启动目录中的开发提示文件。
归档器也排除根目录的 `steam_appid.txt`，避免提示文件藏进 `game.eve`。
`restart` 为 never/if-needed；development 只能为 never。
正式 Steam 启动配置应使用自己的 AppID、release、required、if-needed，并另做平台验收。

`eve package` 使用显式离线验收模式：**不初始化 Steam、不请求重启、不写成就/统计、不上传**。
optional 的真实候选仍执行 30 帧游戏验收；required 必须被阻止，不能把依赖探针当成已完成游戏验收。
本插件的验证回执明确标记 `platformAcceptance: unverified`。玩家正常启动不自动继承验收模式。
此版本接通普通玩家包的依赖复制；SteamPipe VDF、上传入口、后台启动项与真实测试分支验收尚未交付。

## EveScript

接口由 VM attach 安装，所有 recoverable 失败使用引擎统一 Result 表。
错误参数类型沿用 EveScript 绑定的类型异常；过期/外来操作句柄返回结构化失败。
先取一次代理，在游戏生命周期中保留：

```squirrel
local connected = eve.Steam();
assert(connected.ok);
local steam = connected.value;

// 仅查询，不会隐式重试初始化或联网刷新。
local status = steam.state();
assert(status.ok);
if (!status.value.ready) print(status.value.reason + "\n");
```

| 接口 | 返回 payload / 语义 |
| --- | --- |
| `eve.Steam()` | VM 所有的会话代理；不新建 SDK 会话 |
| `state()` | 本地状态快照：ready、statsReady、stopping、reason、保留操作数、合并通知数 |
| `user()` | 用户缓存快照；steamId 为十进制字符串，避免脚本整数精度和符号问题 |
| `achievement(id)` | 已同步的成就缓存：id、unlocked、unlockTime；不可读时明确失败 |
| `unlockAchievement(id)` | 不透明 Operation 对象，稍后查询结果 |
| `setIntStat(id, value)` | int32 绝对值写入的 Operation；超范围拒绝 |
| `setFloatStat(id, value)` | 有限 float 绝对值写入的 Operation；NaN/Inf 拒绝 |
| `operationStatus(operation)` | 本地状态快照：phase、batch、reason、remoteEffectMayOccur、result |
| `cancelOperation(operation)` | 取消本地等待，不保证撤销已提交的远端效果 |
| `releaseOperation(operation)` | 释放终态槽；活跃请求须先取消或等待终态 |
| `openOverlay(page)` | 请求打开页面，不等于已显示；支持 Friends/Community/Players/Settings/OfficialGameGroup/Stats/Achievements |
| `subscribeOverlay(listener)` | 返回订阅对象；`subscription.dispose()` 幂等取消 |

`operationStatus().value.result` 在 pending 时为 null；终态是**统一 Result 表**。
Succeeded 的 result.value 包含 batch 和 `confirmation: steam.user_stats_stored`。
这是应用级 UserStatsStored 回调确认的提交批次，不承诺每次 setter 的独立远端确认或跨设备即时可见。
同一批次对同一统计项的多次绝对 set 按接纳顺序应用，最终值以后者为准。

最多 128 个操作槽，活跃操作与未释放终态共同占用容量；查询可重复，不隐式淘汰旧回执。
正常流程检查终态后显式 release；句柄不能序列化或跨 VM 使用。
一批在途期间的新请求进入下一批。30 秒本地等待超时后，已发出的请求为 OutcomeUnknown，
继续保留在途归因直至迟到回调到达，不自动重试或错误地确认下一批。
取消/解绑的旧代次也不会被迟到回调重新完成。

SDK 1.65 移除了 RequestCurrentStats，客户端在游戏启动前同步缓存。
插件通过当前 SDK 访问器检查缓存可读性和类型，不伪造默认值。
本地变更、StoreStats 接纳与远端确认分开；缓存写入/提交失败或断线后使统计路径失效，
通过进程重启和官方初始化同步重建，不引入不存在的旧版刷新 API。
其他插件/原生代码不得绕过此会话同时写入同一进程的 Steam 统计，否则无法保证批次归因。

Overlay SDK 回调只复制状态；脚本 listener 在其后的主线程派发阶段调用。
一帧只派发最新 Overlay 状态，合并数可查；全会话最多 128 个 listener，因此一次派发不超过 128 次。
订阅允许在回调中取消/新增；抛出异常会形成可见失败。
VM detach 会清除全部脚本闭包，即使订阅对象仍被保存也不会调用旧 VM。
软重载脚本保留会话；同 VM 中旧订阅需由游戏显式 dispose，重建 VM 会使旧 epoch 的全部代理失效。
暂停游戏仍由引擎驱动 pump；停止接单早于退出脚本，解绑早于 VM 销毁，最后关闭 Steam，不在析构时提交数据。

## 复现验证

```sh
cmake -S plugins/steam -B build/steam-plugin-debug \
  -DEVEngine_DIR=/path/to/eve-sdk/cmake -DSTEAMWORKS_SDK=/path/to/steamworks/sdk \
  -DCMAKE_BUILD_TYPE=Debug -DEVE_STEAM_TESTS=ON \
  -DEVE_STEAM_TEST_ENGINE_SOURCE=/path/to/EVEngine -DEVE_STEAM_SANITIZERS=ON
cmake --build build/steam-plugin-debug --target steam_package steam_tests
ctest --test-dir build/steam-plugin-debug -C Debug -L steam --output-on-failure --no-tests=error
python3 scripts/verify_steam_plugin.py --sdk /path/to/eve-sdk \
  --steamworks-sdk /path/to/steamworks/sdk --work /path/to/new-validation-directory
```

领域测试使用注入时钟和 test-only backend；每个 zeroerr case 由独立 CTest 进程执行。
真实 SDK 验证脚本另外构建一个明确命名的 `steam-contract-fixture`，以**生产绑定和 Core 源码**测试活跃操作回执、取消和订阅。
它不链接进正式 steam 包，也不代表真实 Steam Ready。
官方 adapter 则验证真实 InitEx 不可用诊断、软重载、required 离线阻止、30 帧真实候选、
只读安装目录和运行库篡改失败。没有 AppID/客户端权限时，不声称已验证远端成就、统计和 Overlay 显示。
插件动态 API 目前通过本页发现，尚未加入宿主离线生成的 Binding Contract 索引。

## 边界与完成范围

六面边界以源代码为准：E1 为生命周期工厂，E2 为 common 公共 SDK 与官方 Steam SDK，
E3 为本插件拥有的代际操作槽/VM 绑定（无 ECS/Link），E4 为受 epoch 管理的 Overlay Observer/Subscription，
E5 为 `SteamPlugin.cpp` 中的 VM 代理绑定，E6 为现有 plugin 命令和验证工具，无新增 MCP family。
无另一套 provider registry、Promise、Result 或架构 JSON catalogue。
平台 I/O 非确定性；超时用构造时注入的单调时钟，不参与 simulation/replay，也不使用业务 RNG。
本机验证范围及未完成的发布链见 [实施记录](../../docs/dev/validation/2026-11-13-steam-plugin.md)。
