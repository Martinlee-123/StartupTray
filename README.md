# StartupTray

Windows 10 / 11 x64 的开机启动项管理工具。把常用应用固定到系统托盘，在详细管理中按分类整理启动项、查看变化、恢复之前的开关状态。

**v0.9.13 RC 2** · 简体中文 / 繁體中文 / English · C++17 / Win32 · [English guide](packaging/README.en.md)

[下载免安装版 ZIP](https://github.com/Martinlee-123/StartupTray/releases/download/v0.9.13-rc.2/StartupTray-v0.9.13-RC2-Portable-x64.zip) · [下载 MSI 安装包](https://github.com/Martinlee-123/StartupTray/releases/download/v0.9.13-rc.2/StartupTray-v0.9.13-RC2-Setup-x64.msi) · [下载源码](https://github.com/Martinlee-123/StartupTray/releases/download/v0.9.13-rc.2/StartupTray-v0.9.13-RC2-Source.zip) · [SHA-256 校验值](downloads/SHA256SUMS.txt) · [使用手册](StartupTray-src/README.md)

## RC 2 候选版

[GitHub 预发布页](https://github.com/Martinlee-123/StartupTray/releases/tag/v0.9.13-rc.2) · [测试记录和限制](docs/QA.md) · [安装、升级和签名测试](https://github.com/Martinlee-123/StartupTray/actions/runs/52220961607) · [公开下载与更新验证](https://github.com/Martinlee-123/StartupTray/actions/runs/52221218043)

- 设置 → 版本与更新。发现新版后，可查看发布页或下载并校验安装包。程序核对 SHA-256、Windows 签名、发布者证书、产品与版本。验证不通过就停止。RC 2 未签名，升级请使用上方手动下载链接。
- 静默启动时按需读取 Windows 系统目录。五轮本机测试中，打开面板前的主进程工作集中位数从 10.39 MiB 降至 9.32 MiB。短时目录查询进程的中位耗时为 201 毫秒。
- 详细管理首次打开会显示六步引导。按 F1 重播，按 Esc 跳过。想先体验，请解压免安装包，双击 Try-Demo.cmd。
- 已通过云端全新安装、从 RC 1 升级、降级拦截和卸载测试。旧版用户请先处理延迟启动计划，从托盘退出旧版。详见[升级与卸载说明](docs/RC2.md)。

![启动来源的示例画面](samples/Sources.png)

## 常用操作

- 按 Ctrl + F 输入 wx 找微信，或用空格组合应用、路径和发布者等关键词。首字母匹配支持常用简体汉字。
- 点「精简启动项」先看预览，或在「自定义」场景中逐项选择。确认应用后才会更改启动开关。
- 通知中心汇总新增应用、重新开启记录、读取和备份状态、本次运行的更新检查结果。检查更新只在手动确认后联网。
- 快捷面板缓存未命中时在后台读取应用信息。超时可直接重试。来源未读全时显示已读数量，按 F5 重新扫描。
- 启动体检采样后可按累计 CPU 时间或内存工作集排序。这些数值不能代表实际开机耗时。

![通知中心显示示例数据](samples/Alerts.png)

[自定义场景](samples/Custom.png) · [设置页](samples/Transfer.png) · [测试记录和限制](docs/QA.md)

## 新手引导

首次进入详细管理时，虚线框会依次标出开关、图钉、分类、搜索、操作历史和快捷面板。点击虚线框或「下一步」即可前进，引导期间不会操作框内的开关。

- 按左右方向键切换步骤，按 Esc 跳过。常规模式会记住「完成」或「跳过」的选择。
- 按 F1 或打开「使用指南 → 新手引导」即可重播。演示模式每次启动都会重新展示引导。

![启动开关旁的第一步引导](samples/Tour.png)

[深色模式下的图钉引导](samples/Tour-pin.png) · [小窗口中的分类引导](samples/Tour-small.png) · [完整启动概览](samples/Demo.png)

## 先用示例试一遍

1. 下载免安装版，将压缩包完整解压到一个固定文件夹。
2. 双击 `Try-Demo.cmd`，确认窗口标题中有 **RC 2** 和 **演示模式**。用 16 个示例应用练习开关、置顶、拖动分组和恢复。关闭演示后会清空示例中的改动。
3. 要管理本机应用，先从托盘退出旧版，再双击 `Open-Manager.cmd`。更改通常在下次登录生效，已经运行的程序会继续运行。

> 当前是未签名测试版。请核对下载来源和校验值，保留系统保护设置。免安装版与 MSI 版共用当前账户的本地配置。若使用过延迟启动，请先阅读[更新和卸载说明](StartupTray-src/README.md)。

## 主要功能

| 使用场景 | 操作 |
| --- | --- |
| 快速调整常用开关 | 在卡片右上角点击图钉，随后从托盘打开快捷面板。 |
| 找到所有已开启的应用 | 在专业视图点击「已开启」数字。窄窗口可以通过「全部应用」筛选。 |
| 整理启动项 | 展开分类、拖动排序或新建分类，按需要切换简洁和专业视图。 |
| 查看变动 | 按 `Ctrl + L` 查看时间线和手动快照。按 `Ctrl + H` 查看本工具的操作历史及可恢复项。 |
| 分场景管理 | 按 `Ctrl + T` 选择办公、游戏或精简场景，预览变更后再应用。 |
| 了解启动项 | 打开「启动体检」，查看文件路径、重复目标和运行中进程的资源采样。 |

### 快捷面板

<img src="samples/Quick.png" width="382" alt="快捷面板，显示常用应用的开关和分类">

[深色简洁视图](samples/Simple.png) · [时间线](samples/Timeline.png) · [启动体检](samples/Impact.png)

## 使用边界

- 程序主要读取 Run、StartupApproved 和启动文件夹。权限、系统策略和应用自行注册都可能影响清单。无法确认状态的项目会保留原记录。
- 设置与记录保存在当前账户的 `%LOCALAPPDATA%\StartupTray`。请勿将本机启动记录、日志、快照或包含个人路径的截图上传到公开问题中。
- 工具不会自行开启随登录启动。启用延迟计划后，移动或卸载程序前应先取消延迟并恢复对应开关。
- 当前为未签名预发布版。Windows 10 和 11 的真实注销、重启及多显示器环境尚未完成验收。详见[测试说明](docs/QA.md)。

## 编译和验证

在 Windows 上准备 PowerShell 和 x64 MinGW-w64 工具链，确保 `g++` 与 `windres` 可用。在仓库根目录运行以下命令。

```powershell
.\StartupTray-src\build.ps1 -OutDir .\build
.\build\StartupTray.exe --demo
```

[编译、测试与打包步骤](BUILD.md) · [RC 2 测试说明](docs/QA.md) · [RC 1 测试说明](docs/QA-RC1.md) · [Beta 10 测试说明](docs/QA-Beta10.md) · [Beta 8 测试说明](docs/QA-Beta8.md) · [Beta 4 测试说明](docs/QA-Beta4.md) · [包含 Beta 3 的下载目录](downloads/) · [Beta 3 测试记录](docs/QA-Beta3.md)
