# StartupTray 0.9.12 RC 1

Windows 10 / 11 x64 候选版，程序和 MSI 均未签名。请核对来源与 SHA-256，保留 Windows 安全保护。

- 打开「通知中心 → 读取与备份」查看五个启动来源，区分零条目、状态未知、读取不完整与权限不足。按 F5 重新扫描并重连失效的监听。
- 面板隐藏 20 秒后释放页面、图标及程序信息缓存。下次打开会重新核对开关状态。
- 版本检查能区分 Beta、RC 和正式版。只在确认后联网，不自动安装更新。

## 试用和升级

先完整解压免安装版，双击 Try-Demo.cmd 体验六步引导。按 F1 可重播。需要管理本机时，先从托盘退出旧版，再打开 Open-Manager.cmd。

若设置过延迟启动，请先在原程序中取消延迟并核对开关。安装版可在退出程序后运行新版 MSI。卸载会保留当前账户的偏好和已修改的启动开关。

[使用手册](https://github.com/Martinlee-123/StartupTray/blob/main/StartupTray-src/README.md) · [本机验证记录](https://github.com/Martinlee-123/StartupTray/blob/main/docs/QA.md)
