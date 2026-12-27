# StartupTray 0.9.9 Beta 4 · 0.9.9.4

Windows 10 / 11 x64。可读取 0.9.4 的旧版设置。完整使用、隐私和卸载说明在 StartupTray-src/README.md 及 packaging/README.en.md。

## 重新编译与验证

需 PowerShell 和 x64 MinGW-w64 的 g++、windres。验证版本为 GCC 15.2.0。以下命令从本目录执行，使用独立测试和发布目录。

~~~powershell
.\StartupTray-src\build.ps1 -Test -OutDir .\suite
.\suite\StartupTray-tests.exe --stress
.\suite\StartupTray-tests.exe --benchmark
.\StartupTray-src\build.ps1 -OutDir .\build
python .\packaging\verify_demo.py .\build\StartupTray.exe
Get-FileHash .\build\StartupTray.exe -Algorithm SHA256
~~~

测试用样例、临时文件夹及 RegLoadAppKeyW 私有注册表写入操作。清单扫描和 --benchmark 只读真实项目。测试程序不触发真实延迟目标、UAC 或注销。若运行环境不支持独立注册表，控制台会显示跳过。--demo 是独立的示例窗口。

## 生成分发包

使用 Python 3 和 Windows 自带的 Windows Installer、makecab、expand。无需第三方 Python 依赖。最后一个参数须是新目录，避免覆盖发布结果。

~~~powershell
python .\packaging\package.py .\StartupTray-src .\build\StartupTray.exe .\suite .\packages
~~~

也可将 .\suite 换成 .\samples 来使用附带的四张示例图。脚本会校验压缩包，并从 MSI 读取内嵌 CAB，将主程序与离线说明逐字节比较。不会安装或注册产品。示例图包含运行时间，MSI 使用独立包标识，因此不同轮次的压缩包与 MSI 不要求二进制相同。主程序使用无时间戳链接，可比较重新构建的主程序与免安装包中的 SHA-256。此版本仅供测试，后续发布需分配新版本与安装标识，并在独立账户验证真实安装、升级和卸载。
