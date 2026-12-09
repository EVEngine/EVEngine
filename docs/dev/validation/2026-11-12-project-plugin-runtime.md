# 项目插件原生生命周期实施记录

日期：2026-11-12。设计见 [平台插件设计](../superpowers/specs/2026-11-12-platform-plugins-steam-toy-design.md)。
本记录接续 [P1 包管理记录](2026-11-12-project-plugin-packages.md)，解除其中非空声明不能运行或打包的阶段性限制。

## 实际交付

桌面 `plugin add/configure/doctor → run → package → player` 链路接通。
验证器产生不可伪造构造的只读计划；原生映像先注册、后绑定 VM；工厂对象由主机独占。
加载实现归于 common，手动 plugins 模块复用同一加载器，没有从引擎向上包含模块。
项目映像进程驻留、无需写入影子文件；手动热重载与项目管理不能混用同一映像。

主线程协调器负责 start、attach、pump、beginStop、detach、shutdown，失败逆序清理，
清理失败保留进程重启要求。VM 用代际句柄，协调器不保留 Runtime/VM 指针。
标准脚本暂停仍泵送，停止先于退出脚本，解绑先于 VM 销毁，SDK 关闭在 VM 销毁之后。
脚本软重载不重启服务；编辑器宿主循环接入同一 pump/stop。

打包复制内容寻址原生包和版本化 runtime-plan，绑定 runtime 摘要，执行真实 30 帧验收。
验收后重新校验计划摘要及全部插件文件；Windows 等待外部文件锁后重试发布也重新校验。
候选失败不替换已发布目录。只读插件目录不会被启动验证器创建或改写。
SDK 查找使用真实可执行文件路径，修复 macOS 上依赖 /proc/self/exe 的问题。

## 验证证据

- macOS arm64 Debug，`minimal + font` profile，以匹配引擎 pin 的官方第三方预构建包构建并安装实际 SDK 成功。
  plugins 脚本模块被裁剪，项目插件仍可启动；这是该 profile 的 L1/L2 构建链接及 L3/L4 启动/可观察行为证据，不推广为任意模块裁剪证明。
- `cmdline_plugin_project_tests.cpp` 24 cases、126 assertions 全通过；临时 harness 编译真实仓库源，ASan/UBSan，无替代 Result/JSON 实现。
  覆盖元数据事务、失败恢复、包完整性、计划绑定、启动回滚、服务缺席、重入及进程所有权。
- `python3 scripts/verify_project_plugins.py --sdk dist/eve-sdk/macosx-debug --work /tmp/eve-platform-p2-final` 通过。
  证据保存在该本机临时目录的逐步日志与 validation.json；不是提交的构建产物。
  SDK identity：`55c08f66bd3a350593fe30216f66b5841df8ca7d5eb89df6404b0f9fed677005`。
  实际动态库通过安装 SDK 编译；标准循环断言启动状态、单 VM 绑定、暂停逐帧 pump、软重载、退出顺序；
  完成 30 帧图形验收及只读插件目录 player 启动，并检查没有影子映像。
- 同一实际 SDK 的独立子进程验证 10 种场景及精确清理顺序：工厂缺失，start/attach/pump/detach/shutdown 失败，
  optional/required 服务缺席，正常重启请求，验收禁止重启。没有用测试服务宣称 Steam/Toy 已完成。
- 桌面 SDK release consumer gate 接入上述验证脚本。Windows/Linux 路径已接入 CI，尚未在本机执行，不能声称跨平台运行已通过。
- `TMPDIR=/private/tmp PATH=/tmp/eve-platform-tools/bin:$PATH make check` 通过，含架构、分层、脚本测试、格式和测试目录规则。
  TMPDIR 使用 macOS 规范路径以避免现有临时目录别名断言；Python 环境安装仓库检查所需依赖。
  本机 SDL 图形验证在沙箱外运行；未使用桌面截图作为渲染正确性证据。

## 架构规则适用范围

公共 API 使用 Doxygen、明确所有权/线程/重入/成本和 nodiscard Result；跨域生命周期通过 common 的类型化接口连接，
协调器是唯一会话所有者，pump 使用已解析的有序对象，无逐帧字符串服务发现，源码声明 eve-hot-path。
边界以源码为准，不恢复已废除的平行 JSON catalogue：能力输入为生命周期接口，原生注册输出为现有 ModuleManager，
无新增 ECS/Link 或事件总线；脚本面为状态查询和宿主循环钩子，工具面为现有 cmdline 插件命令，无新增 MCP family。
持久格式有 schema/version，未知字段/版本拒绝；现有项目未声明插件与 provider 注册/缺席/错误路径均有覆盖。
不涉及 ECS System、模拟时间/RNG、持久跨域 Link 或第三方源码变更。未使用架构规则例外。

## 尚未交付

协议仍为 exact-SDK 实验接口；不承诺跨 SDK ABI。
真实多 VM 消费端与异步脚本订阅撤销尚需业务 provider 验证；当前真实验证覆盖单 VM 和脚本软重载。
Steamworks SDK 尚未提供，因此 Valve adapter、业务 API、SteamPipe 导出/上传未实施。
Toy 已完成上游源码审计，Web 静态 adapter 与上游迁移未实施。
远程索引、ZIP 安装、多目标锁定、交互配置向导及额外动态依赖文件图仍未交付。
