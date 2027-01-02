Cmdline
=========

这是一个命令行工具模块，是PC-dev版的核心入口，可以执行诸多命令行指令，包括：
1. 创建新工程 create
2. 运行当前程序 run
3. 运行开发服务器 dev-server
4. 打包 zip/package
5. 下载安装平台 SDK get
6. 自动测试 test
7. 查看文档 doc

其中核心是执行、测试、创建、打包

`eve zip` 输出 ZIP32，不支持 ZIP64：条目数最多 65,534，名称最长 65,535 字节，
单项尺寸和总归档偏移必须小于 4 GiB。目录遍历、文件读取、压缩或输出失败会使命令失败，
不会把无法读取的源文件静默漏掉后报告成功。直接 `zip` 失败时可能留下未完成的输出文件；
只有成功返回的归档可供使用。`package` 的候选验证与目录发布规则见下文。

执行逻辑(目录)：
1. 创建脚本VM
2. 查看当前文件夹下是否有启动脚本 boot.nut
    有： 加载
    没有： 加载默认boot脚本
3. 运行脚本

执行逻辑(压缩包)：
1. 加载压缩包内文件系统
2. 创建脚本VM
3. 查看当前文件夹下是否有启动脚本 boot.nut
    有： 加载
    没有： 加载默认boot脚本
4. 运行脚本


开发服务器逻辑：
1. 创建脚本VM
2. 查看当前文件夹下是否有启动脚本
    有： 加载
    没有： 加载默认boot脚本
3. 监视当前文件夹下的文件变动
4. 记录重启点
5. 重载文件夹下脚本变动
6. 运行脚本

测试逻辑：
1. 检测是否有测试配置 test.nut
2. 加载脚本，根据命令行参数执行对应测试
3. 测试除了自动单元测试，还可以执行测试场景，加载人物、地图和剧情

查看文档
根据当前版本，自动查找符号并打开在线文档

构建（build）：
`eve build <platform> [game-path]` 把当前游戏（或指定目录）构建到对应平台。
平台名：android、macos、ios；Android 默认 release，
加 `-d` 为 debug。完全基于打包好的 SDK，不依赖源码、Makefile、cmake 或 NDK：
SDK 自带 android 的 APK 工程模板（`platform/apk`）、预编译 native 库
（`lib/*.so`）和演示游戏壳（`platform/game-shell`）。
流程：复制模板到输出目录（`-o`，默认 `<当前工作目录>/build/eve-android`）→ 注入
游戏资源 → 拷入 .so → 写 `local.properties`（sdk.dir）→ 调用 Gradle
assembleRelease/assembleDebug 产出 APK。SDK 根目录按 `--sdk <dir>`、
`$EVENGINE_SDK`、`<sdk>/bin` 下的 eve 可执行文件位置依次查找。

获取 SDK（get）：
`eve get android` 分两步：
1. 按当前 eve 版本（`v0.1.0-dev` 归一化为 `v0.1.0`）从 GitHub Release 下载
   EVEngine 官方 android SDK（`eve-sdk-android-<tag>.zip`，附 SHA256SUMS 校验），
   解压到 `%LOCALAPPDATA%/EVEngine/sdk/android`（可用 `EVE_SDK_INSTALL_ROOT`
   覆盖；dev 构建可用 `EVE_SDK_TAG` 指定目标 tag，镜像/测试可用
   `EVE_SDK_BASE_URL` 覆盖下载基址）。
2. 安装通用 Android 工具链：command-line tools、platform-tools、
   platforms;android-34、build-tools;34.0.0、Gradle 8.5 以及 JDK 17（Temurin），
   默认安装到 `%LOCALAPPDATA%/Android/Sdk`（可用 `EVENGINE_ANDROID_SDK` 或
   `ANDROID_HOME` 覆盖）。

EVEngine SDK 安装在 `<安装根>/<platform>.install-lock` 内下载和解压，保证候选与目标
在同一文件系统。该目录同时作为每平台的安装者互斥锁；已有锁时不会清理它，也不会开始下载。
校验通过后，旧 SDK 先重命名为锁目录内的 `previous`，再将候选重命名到目标。
发布失败会恢复旧 SDK；恢复也失败时保留整个锁目录并返回旧 SDK 的恢复路径。
普通下载、校验和解压失败不改变已有 SDK。

这是带失败恢复的目录发布，不是断电原子替换：两次重命名之间目标路径会短暂缺席。
安装锁只协调安装者，不锁定其他读取者，安装期间需停止使用目标 SDK。
进程中断后应先检查锁目录及目标：若目标缺失而 `previous` 存在，应将它恢复到目标；
确认现有 SDK 或恢复副本完整后，才移除锁目录重试。不要直接删除含 `previous` 的锁目录。

完成后 `eve build android` 即可直接构建 APK，不需要源码 / Makefile /
Android Studio / NDK / 任何系统工具。环境变量持久化文件为
`<sdk>/eve-android.env`（含 ANDROID_HOME / JAVA_HOME / GRADLE_HOME /
EVENGINE_SDK），`eve build` 会自动读取它来定位 android SDK。

### Verified desktop packages

`eve package <game> --sdk <sdk> -o <output>` snapshots the project, compiles every
`.nut` file (including scripts not imported by `main.nut`), and validates imports.
It builds into a private sibling directory, then launches that candidate's runtime
and `game.eve` for 30 update/render/present frames, with a 60-second timeout
(180 seconds on macOS Intel to allow cold MoltenVK pipeline compilation with
validation enabled).
Initialization and frame exceptions fail acceptance. A display/Vulkan/audio setup
is required just as for `eve run`; on headless Linux use the documented Xvfb setup.
The target runtime must run on the packaging host. The browser/WASM host reports
`package` as unsupported because it cannot launch a native SDK runtime. Foreign
SDKs and older runtimes without the acceptance protocol fail instead of producing
a verified package.
Editor-host games are currently unsupported by this bounded acceptance loop.

Only a successful candidate replaces the output directory. Failures preserve the
previous package; concurrent writers to the same output are rejected. Publication
uses directory renames with rollback; if rollback fails, the previous directory is
retained at the reported recovery path. Interrupted jobs can leave a sibling
`.package-lock` directory, which must be inspected before retrying. Output and
source directories must not contain one another.

The package includes `acceptance.log` and `build-identity.manifest`. The latter is
UTF-8 key/value data with schema `eve.package-build`, version `1`, SHA-256 identities
for the exact tested archive and runtime, a combined content build ID, build time, script count and acceptance
frame count. Readers ignore unknown keys and reject unsupported versions; version
1 has no earlier format to migrate. These hashes identify contents, not signatures.
Thirty frames are startup smoke acceptance; project-specific gameplay acceptance
remains additional verification.

Android build 输出不得等于或包含游戏源目录，也不得与 EVEngine SDK、Android SDK、JDK、Gradle 目录重叠（解析符号链接/junction 后检查）。允许输出位于游戏内，但复制游戏时排除该输出子树。路径和 SDK 模板/库预检失败保留原输出；开始组装后失败可能留下部分工程。调用者应保证构建期间输入和输出无并发修改。复制、配置写入、Gradle 失败或没有非空 APK 均返回非零状态。

### Apple SDK consumer apps

Apple assembly requires macOS, Xcode command line tools (including `/usr/bin/python3`),
and the SDK matching the target architecture. No CMake, Ninja or engine rebuild is
needed for script-only games. The host CLI passes an argv vector to the canonical
`share/eve/tools/apple_package.py` installed in the target SDK; it does not invoke a
shell. Android's existing Gradle build path is unchanged.

```sh
eve build macos ./game --sdk /path/to/macosx-arm64 -o ../mac-output \
  --name MyGame --bundle-id com.example.mygame --version 1.0.0

eve build ios ./game --sdk /path/to/ios -o ../ios-output \
  --name MyGame --bundle-id com.example.mygame \
  --sign-identity '<certificate SHA-1 or exact name>' --profile /path/to/development.mobileprovision
```

macOS produces a local ad-hoc signed `.app`; this is not Developer ID distribution
or notarization. Its dylibs live in `Contents/Frameworks`, its game and MoltenVK
manifest in `Contents/Resources`. The runtime reads that manifest without modifying
the signed bundle. Relative driver paths remain valid after relocation.

iOS produces a development-signed `.app` and `.ipa`. A valid profile must authorize
the bundle ID, signing certificate and optional `--device <UDID>`. The certificate
must have its private key in an unlocked keychain. `--device` installs and launches
the app through Xcode's `devicectl`; trust, Developer Mode and an unlocked device
remain prerequisites. Distribution/App Store export is a separate future workflow.
`--unsigned` explicitly assembles an unsigned app only and cannot install it.
`--simulator` requires a simulator-built SDK and uses ad-hoc signing; a device SDK
is rejected. The regular release iOS SDK remains device-only.

Apple apps use the selected SDK configuration; Android-only `-d`/`-r` flags are rejected.
The default output is `<game-name>-<platform>` beside the game directory.
Output must be a new directory outside both inputs. The helper owns a private
sibling staging directory; failed assembly/signing never publishes a partial app.
The game requires `config.nut` and `main.nut`; resource symlinks are rejected.
Bundle settings are applied before nested code and then the app are signed.

Consumer gates use `scripts/test_apple_sdk.py`. Both macOS architectures build and
run the installed SDK's `.app`, observe the game startup marker and verify the
signature again after running. The simulator gate installs a simulator SDK, then
uses the candidate macOS CLI to assemble, sign, install and run a new consumer game.
Formal releases additionally require development signing secrets and validate a
signed device app/IPA; missing credentials fail this gate. PR previews exercise
unsigned device assembly and simulator runtime without requiring private keys.
The manual `Apple SDK device acceptance` workflow uses an isolated self-hosted
`ios-device` runner and `IOS_TEST_DEVICE_UDID` repository variable to observe the
published SDK game on a physical device. This hardware gate must be run separately;
a hosted simulator run does not prove physical-device acceptance.

Boundary review (cmdline, Tier C): this change adds only a synchronous CLI/tool
boundary. No ECS components, Links, events, script bindings, capabilities or runtime
module dependency edges change. Process inputs are owning argv strings; child
exit status is checked. Signing/profile data is local to the packaging process;
no additional persistent engine schema or API catalogue is introduced.
