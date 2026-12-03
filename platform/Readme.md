这个目录存放的都是平台相关的项目文件，主要是用来在各个平台打包引擎，用于生成最终的游戏。


## 崩溃报告

游戏发生原生崩溃时，Windows、Linux 和 macOS 的报告进程会在游戏退出后弹窗。
Android 和 iOS 会在应用下次启动时显示上一次原生崩溃的报告。
WebAssembly 由浏览器页面在引擎终止时显示弹窗，浏览器标签页本身必须仍然可用。
Linux 的弹窗依赖 SDL 可用的桌面对话框后端，纯 Wayland 会话可使用 Zenity。

点击 **Preview on GitHub** 打开预填表单，用户可在提交前查看和编辑摘要。
分享范围包括平台、引擎版本和故障码。正常退出、普通脚本错误和无故障证据的
强制结束不会显示此弹窗。

原生报告保存到 SDL 的 EVEngine/CrashReports 用户数据目录。若设置
`EVE_LOG_DIR`，则保存到其 `crash-reports` 子目录。
设置 `CI` 或 `EVE_NO_CRASH_DIALOG` 可关闭原生弹窗并保留本地报告。
桌面可用 `EVE_TEST_CRASH=1 eve run` 验证崩溃路径。
