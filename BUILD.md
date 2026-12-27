# StartupTray 0.9.12 RC 1 · 0.9.12.1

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

## RC 1 验证范围

RC 1 增加五个启动来源的状态与错误码、监听失效后重连、隐藏面板后的缓存释放和候选版比较测试。旧版本使用 downloads/latest.txt 获取 Beta 版本，RC 使用 downloads/candidate.txt。后续安装包必须递增三段式产品版本以通过 Windows Installer 的升级判断。

新增测试覆盖拼音首字母、多关键词、路径及英文缩写、未创建工作线程、超时和过期结果、连续刷新时的线程上限、五个来源的读完数量、切页后的更新结果、自定义场景、精简预览、通知跳转和资源排序。测试响应来自内存，不向版本服务器发送样本。

快速面板的性能测试先读取本机启动项，再绘制离屏画面。分别记录可操作首帧、等后台读取结束后带图标的首帧，以及接下来 20 次打开的中位数和 P95。完整首帧包含等待后台线程的时间。空闲内存取自打开面板前的测试进程，包含共享 DLL 的工作集与专用工作集分列。结果受 Windows 文件缓存和本机启动项影响，不能直接推断用户点击托盘图标到显示器呈现画面的延迟。

测试套件在临时目录向日志处理函数传入模拟异常，并检验日志内容、容量与不相关文件的保护。不会故意使正在使用的应用崩溃。

配置测试覆盖可移植文件往返、校验失败、并发修改、回滚和示例隔离。版本检查测试使用固定响应，不依赖实时联网。发布候选包时请同步更新 downloads/candidate.txt，采用 v0.9.12-rc.1 格式。MSI 产品版本用前三段 0.9.12，文件版本为 0.9.12.1。后续升级应递增前三段中的至少一段并分配新 ProductCode，保持 UpgradeCode 不变。

## 生成分发包

使用 Python 3 和 Windows 自带的 Windows Installer、makecab、expand。无需第三方 Python 依赖。最后一个参数须是新目录，避免覆盖发布结果。

~~~powershell
python .\packaging\package.py .\StartupTray-src .\build\StartupTray.exe .\suite .\packages
~~~

也可将 .\suite 换成 .\samples 来使用附带的五张示例图。脚本会校验压缩包，并从 MSI 读取内嵌 CAB，将主程序与离线说明逐字节比较。不会安装或注册产品。示例图包含运行时间，MSI 使用独立包标识，因此不同轮次的压缩包与 MSI 不要求二进制相同。主程序使用无时间戳链接，可比较重新构建的主程序与免安装包中的 SHA-256。此版本仅供测试，后续发布需分配新版本与安装标识，并在独立账户验证真实安装、升级和卸载。

## 安装验证

在仓库根目录运行 python -B packaging/verify_install.py，只核对下载校验值、包内容和产品标识。单独的源码包需通过 --downloads 指向含本版 ZIP、MSI、Beta 10 MSI 和 SHA256SUMS.txt 的下载目录。

--hosted-install 仅供 GitHub 托管的全新 Windows 测试机使用。它将验证全新安装、开始菜单快捷方式和安装目录、运行演示、卸载、从 Beta 10 升级、拒绝降级和再次卸载。测试不会发起注销或重启。若安装测试失败，不应将 RC 标成已通过安装验收。
