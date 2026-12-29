# OrbitDesk Windows x64 构建与安装

## GitHub Actions

1. 登录 GitHub，进入 [fmjj-ai/Lumedesktop 的 Actions 页面](https://github.com/fmjj-ai/Lumedesktop/actions)。如果 Fork 尚未启用 Actions，先阅读并确认启用仓库工作流。工作流只需读取源码，无需添加密钥或上传本机文件。
2. 向分支 `desktop/classic-island` 推送提交即可触发 **Windows Desktop**。如果首次启用前错过推送，可在 GitHub 切到该分支，编辑 README 并提交一次，或在已有运行的右上角选择 **Re-run all jobs**。手动 **Run workflow** 要求默认分支也有此工作流；合并至 main 后可直接选择分支运行。
3. 在运行详情中核对分支与提交号。完成后从页面底端 **Artifacts** 下载，产物保留 14 天。没有上传到 Releases。

| 下载名 | 内容 |
| --- | --- |
| OrbitDesk-Windows-x64-setup | 解压后运行 OrbitDesk-1.2.0-x64.exe。SHA256SUMS.txt 是安装程序的校验值。 |
| OrbitDesk-Windows-x64-portable | 解压到独立、可写的空目录，保留所有文件，双击 LumeShell.exe 运行；LumeLauncher.exe 是上游保留的辅助入口，不是主程序。 |

## 运行与配置

使用 Windows x64 和 Microsoft Edge [WebView2 Evergreen Runtime](https://developer.microsoft.com/microsoft-edge/webview2/)。个性化材质依赖系统版本。先从系统托盘退出原桌面程序，不要同时运行两套 Dock 和任务栏管理器。安装器使用当前用户权限，默认目录为 %LOCALAPPDATA%\Programs\OrbitDesk，不要选原版安装目录。免安装版和安装版读取同一用户的 OrbitDesk 配置位置，不要同时运行。设置路径由 HKCU\Software\OrbitDesk 记录，新配置优先使用程序旁 Data。旧版设置和剪贴板不会自动迁移。

安装器未签名，不打包上游私有服务、签名通知身份或第三方 mpv 播放器。Windows 消息接收、账号和在线服务与官方成品不等价。要在本机启用原版动态壁纸播放器，退出后仅将自己有权使用的 mpv.exe 和 d3dcompiler_43.dll 放到程序旁的 wallpaper-runtime 文件夹，保留随包的 lume-mpv-stream.dll；不要上传这些文件和个人配置。更新通过本分支的 Actions 获取，不从官方客户端更新。

## 构建环境与入口

工作流使用 Windows Server 2022 x64、PowerShell 7、Visual Studio 2022 C++ x64/x86 工具、Windows SDK 26100（含 C++/WinRT）、CMake 3.25 及以上、Ninja 和 Inno Setup 6。配置时从 NuGet 获取固定版本并校验 WebView2 SDK。入口为 native-rebuild/packaging/Build-Desktop.ps1 和 Package-Desktop.ps1，从仓库根目录依次执行即可。使用干净的输出目录，已有 dist/OrbitDesk 时先移走旧产物。安装包使用 packaging/LumeSetup.iss 和安装后 UI 校验，安装包及免安装目录位于 dist。不要用上游的 package-original-pages.ps1 发布本分支。

主项目许可为 AGPL-3.0。每个构建的 SOURCE.txt 指向同一提交的源码，具体组件的来源与授权见 THIRD-PARTY.md 和 licenses。重新分发时请保留许可和对应源码，并自行核对第三方组件的分发条件。
