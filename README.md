# OrbitDesk Native 1.2.0 · Windows x64

这是基于 [Lume 1.2.0 完整原生客户端](https://github.com/HloongDev/Lumedesktop/tree/1883ecf9f3d69cd0bcfb52edbc2312d6b21b1d6f) 的非官方个人定制版，保留原生桌面、设置界面、灵动岛液态材质、缩放与动画。

- **启动台**：经典小窗，默认 900 × 540 DIP，材质跟随 Dock。可在 Dock 设置中独立调整窗口大小和图标大小。
- **灵动岛**：保留即时提醒和待办处理，不显示或写入提醒历史，也不接收拖放暂存。已有归档和原文件不受影响，复制的文件仍可进入剪贴板历史。
- **顶部状态栏**：默认磨砂。选择液态后，内置下拉菜单、控制中心、壁纸和小组件面板跟随使用液态材质。Windows 和其他应用的原生菜单保持原样。
- **剪贴板**：在灵动岛设置中启用剪贴板历史后，从展开的岛内切到剪贴板。点锁图标切换锁定，金色锁定项始终在顶部。箭头或拖动只在本组内移动。清除、过期和退出时清空都保留锁定项。手动移动普通项后，主动切换排列方式可恢复自动排序。若锁定项占满容量，请解锁部分记录或调高保留条数。

## Windows 云端构建

向 `desktop/native-120-classic` 推送提交后，打开 [GitHub Actions](https://github.com/fmjj-ai/Lumedesktop/actions/workflows/windows-desktop.yml)，进入对应提交的成功任务，在 **Artifacts** 下载 `setup`（安装版）或 `portable`（免安装版），产物保留 7 天。

## 原位升级 Lume 1.2.0

1. 退出托盘程序，备份重要的 `Data` 和 `Wallpapers` 数据。保留原版 Lume，不要先卸载。若还装有独立版 OrbitDesk，先单独备份其数据并卸载独立版。
2. 解压 **setup**，运行 `OrbitDeskSetup-1.2.0.exe`。保留“创建桌面快捷方式”勾选，核对替换提示中的原安装路径（例如 `D:\lume`），确认后继续。不要用免安装版解压覆盖原目录。
3. 用原 Windows 账号从 **OrbitDesk** 启动。安装器沿用同一条卸载记录，只移除指向该安装的标准 Lume 快捷方式。后续安装版继续使用同一目录。

安装器保留数据和壁纸目录。首次运行时，原有私有设置优先；可读取的旧版设置、Dock 布局和剪贴板从同位置的旧数据接续。已删除的独立版默认存储位置会重新定位，手选目录和待迁移位置不重置。旧壁纸库可继续读取，播放状态可能需要重新选择。

本构建没有官方签名，不自动注册签名通知身份。个性化材质的系统要求与上游一致。打包依赖及其许可见 [THIRD-PARTY.md](THIRD-PARTY.md)，个人构建不代表已取得所有外部资源的再分发许可。

## 快速开始

准备好[构建环境](BUILDING.md)后，在源码根目录打开 PowerShell：

```powershell
# 仅编译客户端
.\Build.cmd

# 编译并生成本地安装包。将路径换成已下载的正式版安装器，无需安装。
.\Build.cmd -Installer "D:\Downloads\LumeSetup-1.2.0.exe"
```

打包时会校验并导入任务栏运行依赖、播放器、DirectX 组件和字体。主程序、图标宿主、安装辅助程序、玻璃材质、最小化动画及壁纸插件由本地编译。自编译版本没有官方签名，也不自动注册需要签名的 Windows 通知身份。详细的输入、验收方法和差异见[构建说明](BUILDING.md)。

## 源码入口

| 内容 | 位置 |
| --- | --- |
| 主程序、设置界面、会员对话框 | [原生主入口](native-rebuild/apps/settings-shell/main.cpp) · [界面](native-rebuild/apps/settings-shell/) |
| Dock、启动台、顶部菜单栏 | [Dock](native-rebuild/platform/windows/dock/) · [菜单栏](native-rebuild/platform/windows/menu_bar/) |
| 灵动岛、桌面组件、鼠标美化 | [灵动岛](native-rebuild/apps/settings-shell/island/) · [组件](native-rebuild/apps/settings-shell/widgets/) · [鼠标](native-rebuild/apps/settings-shell/mouse/) |
| 账号、壁纸和设置 | [账号客户端](native-rebuild/core/account/) · [壁纸](native-rebuild/apps/settings-shell/wallpaper/) · [共享会话](native-rebuild/apps/shell/) |
| 安装与升级 | [打包脚本](native-rebuild/tests/scripts/package-remake.ps1) · [安装器](native-rebuild/packaging/LumeRemakeSetup.iss) |

在线功能仍需连接对应服务，并遵循账号权限。服务端、运营工具、真实用户数据和签名凭据不属于本仓库。

[更新记录](CHANGELOG.md) · [源码版本](SOURCE-REVISION.txt) · [第三方许可](THIRD-PARTY.md)

## 许可

Copyright (C) 2026 Lume 作者

本仓库中由 Lume 作者编写的代码按 [GNU Affero General Public License 第 3 版（AGPL-3.0）](LICENSE) 发布。你可以按许可条款使用、研究、修改和再分发这些代码。本程序按现状提供，不提供任何担保。第三方组件保留各自的许可。

本授权不包括使用 “Lume” 名称、标志和图标的权利。分发修改版时，请使用你自己的名称和图标。
