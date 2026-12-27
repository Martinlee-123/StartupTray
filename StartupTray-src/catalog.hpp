#pragma once
// A line represents one program or product family. The first field is the
// display name. Additional fields are exact names, component IDs or EXE stems.
// clang-format off
namespace st {
struct CatalogSection {Category group; const wchar_t* records;};
inline constexpr CatalogSection catalog[] = {
    {Social, LR"APP(
微信|WeChat|Weixin|微信电脑版|WeChatApp|WeixinApp
QQ|QQNT|Tencent QQ|腾讯QQ NT|腾讯QQ
企业微信|WeCom|WXWork
飞书|Lark|Feishu
钉钉|DingTalk
腾讯会议|WeMeet|WeMeetApp|WeMeeting|Tencent Meeting|wemeet
阿里旺旺|AliWangWang|AliIM
千牛|Qianniu|AliWorkbench
TIM|Tencent TIM
YY 语音|YY|YYClient
KOOK|开黑啦|KaiHeiLa
Discord|DiscordCanary|DiscordPTB|com.squirrel.Discord.Discord|com.squirrel.DiscordCanary.DiscordCanary
Telegram|Telegram Desktop
Slack|com.squirrel.slack.slack
Microsoft Teams|ms-teams|Teams|TeamsMachineInstaller|MicrosoftTeams|com.squirrel.Teams.Teams
Zoom|Zoom Workplace|Zoom Meetings|ZoomUMX
WhatsApp|WhatsApp Desktop
Signal|Signal Desktop
LINE|LINE Launcher
Skype|SkypeApp|Skype for Desktop
Skype for Business|lync
Cisco Webex|Webex|CiscoCollabHost|WebexHost
Cisco Jabber|CiscoJabber
TeamSpeak|ts3client_win64|ts3client_win32
Mumble
Element|Riot Desktop
Viber|ViberPC
KakaoTalk
Zalo
Trillian
Pidgin
Miranda NG|Miranda64|Miranda32
Mattermost|Mattermost Desktop
Rocket.Chat|RocketChat
Zulip
Wire|Wire Desktop
Guilded
Revolt|Revolt Desktop
Session|Session Messenger
Jitsi Meet|Jitsi Meet Electron
RingCentral|RingCentral Meetings
GoTo Meeting|GoToMeeting
BlueJeans
qTox
网易会议|NetEase Meeting
飞鸽传书|IPMsg
百度如流|Infoflow|如流
腾讯通 RTX|RTX|RTXClient
华为云 WeLink|WeLink
好视通|Fmeeting
抖音聊天|DouyinChat
Messenger|Facebook Messenger
Ferdium
Franz
Rambox
Beeper
HexChat
mIRC
Halloy
Chatterino
)APP"},
    {Office, LR"APP(
Word|Microsoft Word|WINWORD
Excel|Microsoft Excel
PowerPoint|Microsoft PowerPoint|POWERPNT
Outlook|Microsoft Outlook|olk
OneNote|Microsoft OneNote|Send to OneNote|ONENOTEM|发送到 OneNote
Microsoft Publisher|MSPUB
Microsoft Access|MSACCESS
Microsoft Visio|Visio
Microsoft Project|WINPROJ
Microsoft To Do|Microsoft To-Do
Microsoft Whiteboard|Whiteboard
Microsoft Power BI|PBIDesktop|Power BI Desktop
Microsoft Power Automate|Power Automate Desktop|PowerAutomateDesktop|PAD.Console.Host|Power Automate
WPS Office|WPS|WPS Office Cloud|wpscloudlaunch|wpscenter|wpscloudsvr|kingsoft office|WPS Office 系统办公助手|wpsnotify
LibreOffice|soffice|LibreOffice Quickstarter
Apache OpenOffice|OpenOffice|OpenOffice.org
ONLYOFFICE|DesktopEditors|ONLYOFFICE Desktop Editors
SoftMaker Office|TextMaker|PlanMaker
永中Office|YozoOffice
有道云笔记|YoudaoNote|Youdao Cloud Note
印象笔记|YinxiangBiji
Evernote|EvernoteClipper
Obsidian
Notion
Logseq
Joplin
思源笔记|SiYuan
Typora
语雀|Yuque
石墨文档|Shimo
腾讯文档|Tencent Docs|TencentDocs|TencentDocsApp
金山文档|KDocs
幕布|Mubu
Wolai|我来
FlowUs|息流
flomo|浮墨笔记
Simplenote
Standard Notes|StandardNotes
Notesnook
Trilium Notes|Trilium
Zettlr
MarkText
CherryTree
QOwnNotes
TickTick|滴答清单
Todoist
Trello
Asana
ClickUp
Monday.com|Monday Desktop
Basecamp
WorkFlowy
Any.do
Focus To-Do|番茄ToDo
ManicTime
RescueTime
Toggl Track|TogglDesktop
Clockify
XMind
MindManager|Mindjet MindManager
MindMaster|EdrawMind|亿图脑图
亿图图示|EdrawMax
draw.io|diagrams.net
Miro
Figma|FigmaAgent|Figma Agent
MasterGo
即时设计|JSDesign
墨刀|MockingBot
Canva|可画
Adobe Acrobat|Acrobat|AcroRd32|Adobe Acrobat Reader|Adobe Reader|AcroTray|Adobe Acrobat Speed Launcher
Foxit PDF Reader|FoxitReader|FoxitPDFReader|福昕阅读器
Foxit PDF Editor|FoxitPDFEditor|FoxitPhantomPDF|福昕PDF编辑器
SumatraPDF
PDF-XChange Editor|PDFXEdit
PDF24 Creator|PDF24|pdf24-assistant
Wondershare PDFelement|PDFelement|万兴PDF
ABBYY FineReader|FineReader
Nitro PDF Pro|NitroPDF
Zotero
Mendeley|Mendeley Desktop|Mendeley Reference Manager
EndNote
Citavi
Calibre
Kindle|Amazon Kindle
微信读书|WeRead
Anki
GeoGebra
MATLAB|MathWorks MATLAB
Mathematica|Wolfram Mathematica
RStudio
OriginPro|Origin64
IBM SPSS Statistics|SPSS
Stata|StataMP-64|StataSE-64
Maple
TeXstudio
TeXworks
MiKTeX Console|miktex-console
LyX
Notepad++|notepad++ portable
Visual Studio Code|Code|VSCode|Code - Insiders
VSCodium|codium
Visual Studio|devenv|Microsoft Visual Studio
IntelliJ IDEA|idea64
PyCharm|pycharm64
WebStorm|webstorm64
CLion|clion64
DataGrip|datagrip64
JetBrains Rider|rider64
GoLand|goland64
Android Studio|studio64
Eclipse|Eclipse IDE
Sublime Text|sublime_text
Mozilla Thunderbird|Thunderbird
Foxmail
网易邮箱大师|MailMaster|Netease Mail Master
eM Client|MailClient
Mailbird
Spark Mail|Spark Desktop
Mailspring
DeepL|DeepL Translator
网易有道翻译|YoudaoDict|有道词典
欧路词典|eudic
金山词霸|PowerWord
QTranslate
Pot 翻译|pot-desktop
GoldenDict
讯飞听见|iFlyRec
Goodnotes
ClassIn
希沃白板|EasiNote|SeewoWhiteboard
学习通|Xuexitong
)APP"},
    {Assistant, LR"APP(
ChatGPT|OpenAI ChatGPT
Codex|OpenAI Codex
Claude|Claude Desktop|Anthropic Claude
DeepSeek
豆包|Doubao
腾讯元宝|元宝|Yuanbao
ima|ima.copilot|ima copilot
Kimi|Kimi Desktop
通义千问|Qwen|千问|通义
文心一言|文小言|Wenxiaoyan
讯飞星火|iFlySpark
智谱清言|Zhipu Qingyan
Microsoft Copilot|Copilot
MiniMax|com.minimax.agent.cn|MiniMax Agent
Qoder Work|com.qoder.work|QoderWork
ClawX|app.clawx.desktop
Cherry Studio|CherryStudio
Chatbox|Chatbox AI
Cursor
Windsurf
Trae|Trae CN
Ollama|ollama app
LM Studio|LMStudio
Jan|Jan AI
GPT4All|chat-gpt4all
AnythingLLM|AnythingLLM Desktop
Msty
Open WebUI|OpenWebUI
LobeChat|Lobe Chat
NextChat|ChatGPT Next Web
ChatWise
Perplexity
ComfyUI|ComfyUI Desktop
Pinokio|Pinokio Browser
Stability Matrix|StabilityMatrix
Upscayl
Topaz Photo AI|Topaz Photo AI Desktop
Topaz Video AI
NVIDIA Broadcast|NVIDIA Broadcast UI
NVIDIA ChatRTX|ChatRTX
Krisp
Granola
Whisper Desktop|WhisperDesktop
)APP"},
    {Cloud, LR"APP(
OneDrive|Microsoft OneDrive|OneDriveStandaloneUpdater|OneDriveSetup|OneDriveLauncher
Google Drive|GoogleDriveFS|Google Drive for desktop|GoogleDriveSync
Dropbox|DropboxUpdate
百度网盘|BaiduNetdisk|BaiduYunGuanjia|BaiduYunDetect|百度云管家
阿里云盘|AliyunDrive|com.alicloud.smartdrive|aDrive
夸克网盘|QuarkCloudDrive|QuarkDrive|com.quark.clouddrive
天翼云盘|Cloud189|eCloud
中国移动云盘|和彩云|CMCCCloud
腾讯微云|Weiyun|微云同步助手|WeiyunApp
坚果云|Nutstore|NutstoreClient
123 云盘|123pan|123云盘
华为云空间|HuaweiCloudDrive|HUAWEI Mobile Cloud
小米云服务|MiCloud|Xiaomi Cloud
360 安全云盘|360Cloud|360云盘
iCloud|iCloudDrive|iCloudServices|iCloudPhotos|iCloud for Windows|iCloud Drive
Box Drive|BoxSync
Nextcloud|Nextcloud Desktop
ownCloud|ownCloud Desktop
Syncthing|SyncthingTray|SyncTrayzor
Seafile|Seafile-applet
Synology Drive|SynologyDrive|cloud-drive-ui|Synology Drive Client
Qsync|QsyncClient
Resilio Sync|rslsync|BTSync
MEGA|MEGAsync
pCloud|pCloud Drive
Proton Drive|ProtonDrive
Icedrive
Tresorit
Koofr
Sync.com|SyncTray
IDrive|IDriveTray
Backblaze|bzbui
Amazon Photos|AmazonPhotos
GoodSync|GoodSyncTray
FreeFileSync|RealTimeSync
Duplicati|Duplicati.GUI.TrayIcon
RaiDrive
Mountain Duck|MountainDuck
Cyberduck
Rclone|RcloneBrowser
CloudDrive2|CloudDriveService
FileCloud Drive|FileCloudDrive
Zoolz|ZoolzAgent
SugarSync|SugarSyncManager
Jottacloud|JottacloudDesktop
TeraBox|Dubox
Filen|Filen Desktop
S3 Browser|S3Browser
)APP"},
    {Browser, LR"APP(
Google Chrome|chrome|Google Chrome Canary
Microsoft Edge|msedge
Mozilla Firefox|Firefox|Firefox Developer Edition
Brave|Brave Browser
Vivaldi
Opera|Opera GX|Opera Browser|Opera Browser Assistant|browser_assistant
Chromium
Tor Browser|TorBrowser
Waterfox
LibreWolf
Floorp
Zen Browser|zen-browser
Arc Browser|Arc
Pale Moon|palemoon
SeaMonkey
Basilisk
Maxthon|傲游浏览器
Yandex Browser|YandexBrowser
DuckDuckGo|DuckDuckGo Browser
Avast Secure Browser|AvastBrowser
AVG Secure Browser|AVGBrowser
360 安全浏览器|360se|360安全浏览器
360 极速浏览器|360chrome|360chromeX
QQ 浏览器|QQBrowser|QQ浏览器
搜狗高速浏览器|SogouExplorer|搜狗浏览器
夸克|Quark|Quark Browser|夸克浏览器
UC 浏览器|UCBrowser|UC浏览器
猎豹浏览器|liebao|Cheetah Browser
百度浏览器|BaiduBrowser
百分浏览器|CentBrowser
星愿浏览器|Twinkstar|TWSBrowser
猫眼浏览器|Catsxp
华为浏览器|HuaweiBrowser
联想浏览器|SLBrowser
Slimjet
SRWare Iron
Comodo Dragon
Midori
Naver Whale|whale
Cốc Cốc|coccoc
Mullvad Browser|mullvadbrowser
Sidekick Browser|sidekick
Thorium|Thorium Browser
Falkon
K-Meleon
Min Browser|min-browser
)APP"},
    {Play, LR"APP(
Steam|Steam Client Bootstrapper|steamwebhelper
Epic Games|Epic Games Launcher|EpicGamesLauncher
WeGame|WeGameLauncher|TGP
Xbox|XboxPcApp|XboxApp|Xbox Game Bar|GameBar
EA app|EADesktop|EA Desktop|EALauncher
Origin|Origin Client
Ubisoft Connect|upc|Uplay|Ubisoft Game Launcher
Battle.net|战网|Blizzard Battle.net
Riot Client|RiotClientServices|RiotClientUx
Rockstar Games Launcher|RockstarService|Rockstar Games Social Club
GOG GALAXY|GalaxyClient|GOGGalaxy
itch.io|itch
Playnite|Playnite.DesktopApp|Playnite.FullscreenApp
Nexus Mods Vortex|Vortex
Mod Organizer 2|ModOrganizer
CurseForge|CurseForgeStandalone
Overwolf|OverwolfLauncher
FACEIT|FACEITClient
雷神加速器|Leigod|LeiShen
网易 UU 加速器|网易UU加速器|UU加速器|NeteaseUU|UU Game Booster|uu
迅游加速器|Xunyou|XunyouGame
小黑盒加速器|HeyboxAccelerator|HeyboxAcc
奇游加速器|Qiyou|QiyouClient
腾讯加速器|TencentGameAccelerator
网易云游戏|NeteaseCloudGame
腾讯 START 云游戏|START Cloud Gaming
NVIDIA GeForce NOW|GeForceNOW
Steam Link|SteamLink
Moonlight|Moonlight Game Streaming
Sunshine|Sunshine Service
Parsec|parsecd
Lossless Scaling|LosslessScaling
TapTap|TapTap PC
雷电模拟器|dnplayer|LDPlayer|ldconsole
MuMu 模拟器|MuMuNxMain|MuMuPlayer|MuMuPlayerService|MuMu模拟器
BlueStacks|HD-Player|BlueStacks X|BlueStacksHelper
夜神模拟器|Nox|NoxPlayer
逍遥模拟器|MEmu|MEmuHeadless
腾讯手游助手|GameLoop
RetroArch
Dolphin Emulator|Dolphin
PCSX2|pcsx2-qt
RPCS3
Cemu
PPSSPP|PPSSPPWindows64
Ryujinx
Minecraft Launcher|MinecraftLauncher|Minecraft
Prism Launcher|PrismLauncher
PCL 启动器|PCL2|Plain Craft Launcher
HMCL|Hello Minecraft Launcher
Roblox|RobloxPlayerBeta|RobloxPlayerLauncher
Fortnite|FortniteClient-Win64-Shipping
Apex Legends|r5apex
Dota 2|dota2
Counter-Strike 2|cs2
英雄联盟|League of Legends|LeagueClient|LeagueClientUx
无畏契约|VALORANT|VALORANT-Win64-Shipping
王者万象棋
王者荣耀|Honor of Kings
原神|GenshinImpact|YuanShen
崩坏：星穹铁道|StarRail|Honkai Star Rail
绝区零|ZenlessZoneZero
鸣潮|Wuthering Waves|WutheringWaves
米哈游启动器|HoYoPlay
永劫无间|NarakaBladepoint
炉石传说|Hearthstone
魔兽世界|World of Warcraft
Warframe|Warframe.x64
PUBG|TslGame
Terraria
Stardew Valley|星露谷物语
Hades
Hollow Knight|hollow_knight
Balatro
Among Us
Baldur's Gate 3|bg3|bg3_dx11
Cyberpunk 2077|Cyberpunk2077
Elden Ring|eldenring
Grand Theft Auto V|GTA5
The Sims 4|TS4_x64
Factorio
RimWorld|RimWorldWin64
Civilization VI|CivilizationVI|CivilizationVI_DX12
Medal|MedalTV
Outplayed
Borderless Gaming|BorderlessGaming
JoyToKey
DS4Windows
reWASD|reWASDTray
HidHide|HidHideClient
)APP"},
    {Media, LR"APP(
网易云音乐|cloudmusic|Netease Cloud Music
QQ 音乐|QQMusic|QQ音乐
酷狗音乐|KuGou|KugouMusic
酷我音乐|KwMusic|KuwoMusic
汽水音乐|QishuiMusic
喜马拉雅|Ximalaya
Spotify|SpotifyWebHelper
Apple Music|AppleMusic
Apple TV|AppleTV
iTunes|iTunesHelper
Amazon Music|AmazonMusic
TIDAL
Deezer
MusicBee
foobar2000
AIMP|AIMP3|AIMP4
Winamp|winampa
MediaMonkey
Dopamine
Clementine
Strawberry|Strawberry Music Player
Audirvana
Roon|RoonServer
Plex|Plex Media Server|Plexamp|PlexMediaServer
Jellyfin|JellyfinTray|Jellyfin Media Player
Emby|EmbyServer|EmbyTray
Kodi
VLC|VLC media player
PotPlayer|PotPlayerMini64|PotPlayerMini
MPC-HC|mpc-hc64
MPC-BE|mpc-be64
mpv
mpv.net
KMPlayer|KMPlayer64
GOM Player|GOM
媒体播放器|wmplayer|Windows 媒体播放器|Windows Media Player
哔哩哔哩|bilibili
抖音|Douyin
快手|Kuaishou
爱奇艺|QyClient|iQIYI|QiyiService
腾讯视频|QQLive|Tencent Video
优酷|Youku|YoukuDesktop
芒果 TV|mgtv|芒果TV
搜狐视频|SohuVA
央视影音|CBox|CNTV
虎牙直播|Huya
斗鱼直播|Douyu
Netflix
Disney+|DisneyPlus
OBS Studio|obs64|obs32|obs
Streamlabs Desktop|Streamlabs OBS
哔哩哔哩直播姬|livehime|Bilibili LiveHime
抖音直播伴侣|直播伴侣|LiveBridge
TikTok LIVE Studio|TikTokLiveStudio
XSplit Broadcaster|XSplit.Core
Bandicam|bdcam
Camtasia|CamtasiaStudio
剪映|JianyingPro|Jianying
CapCut
DaVinci Resolve|Resolve
Adobe Premiere Pro|Adobe Premiere|PremierePro
Adobe After Effects|AfterFX
Adobe Media Encoder|AdobeMediaEncoder
Adobe Audition|Audition
Adobe Photoshop|Photoshop
Adobe Illustrator|Illustrator
Adobe InDesign|InDesign
Adobe Lightroom|Lightroom|Lightroom Classic
Adobe Creative Cloud|Adobe Creative Cloud Desktop|Creative Cloud|Creative Cloud Desktop|CCXProcess|AdobeCollabSync|AdobeGCInvoker-1.0
Blender
Cinema 4D|Cinema4D
Autodesk Maya|maya
Autodesk 3ds Max|3dsmax
CorelDRAW|CorelDRW
Affinity Photo|AffinityPhoto
Affinity Designer|AffinityDesigner
GIMP|gimp-2.10|gimp-3.0
Krita
Inkscape
Paint.NET|paintdotnet
PaintTool SAI|sai|sai2
Clip Studio Paint|CLIPStudioPaint
Snagit|SnagitEditor
Wondershare Filmora|Filmora|万兴喵影
Vegas Pro|vegas200
Kdenlive
Shotcut
OpenShot|OpenShot Video Editor
HandBrake
格式工厂|FormatFactory
Shutter Encoder
Audacity
FL Studio|FL64
Ableton Live|Ableton Live 12 Suite
REAPER
Cubase|Cubase13
Studio One|StudioOne
Voicemeeter|voicemeeterpro|voicemeeter8
EarTrumpet
FxSound
Equalizer APO|EqualizerAPO
Dolby Access|DolbyAccess
DTS Sound Unbound|DTSSoundUnbound
Elgato Wave Link|WaveLink
SoundSwitch
IrfanView|i_view64|i_view32
XnView|XnViewMP
FastStone Image Viewer|FSViewer
ACDSee|ACDSee Ultimate
ImageGlass
Honeyview
美图秀秀|XiuXiu
看图王|2345Pic
)APP"},
    {Utility, LR"APP(
Everything|Everything64|Everything Search Engine
PowerToys|Microsoft PowerToys
Snipaste
ShareX
Greenshot
Flameshot
PicPick
FastStone Capture|FSCapture
ScreenToGif
Ditto
CopyQ
ClipboardFusion
Listary
uTools
Flow Launcher|Flow.Launcher
Wox
Quicker|QuickerStarter
Raycast
Keypirinha
Launchy
AutoHotkey|AutoHotkey64|AutoHotkeyU64
WGestures
MouseInc
StrokesPlus|StrokesPlus.net
Fences|FencesPro
Start11|Start11Config
StartAllBack|StartAllBackCfg
ExplorerPatcher
Open-Shell|ClassicStartMenu|OpenShellMenu
TranslucentTB
RoundedTB
TaskbarX
Rainmeter
Wallpaper Engine|WallpaperEngine|wallpaper32|wallpaper64
Lively Wallpaper|Lively|Lively.UI.WinUI
元气桌面|YuanQiDesktop
腾讯桌面整理|DeskGo
小智桌面|XiaoZhiDesktop
火萤视频桌面|huoying
360 壁纸|360wallpaper
F.lux|flux
Twinkle Tray|Twinkle Tray Monitor Brightness Slider
Monitorian
DisplayFusion|DisplayFusionHookApp64
WizTree|WizTree64
TreeSize|TreeSizeFree
WinDirStat
SpaceSniffer
FreeCommander|FreeCommanderXE
Total Commander|TOTALCMD64|TOTALCMD
Directory Opus|dopus
XYplorer
Q-Dir|Q-Dir_x64
OneCommander
Files App|Files.App
TeraCopy
FastCopy
7-Zip|7zFM|7zG
WinRAR
Bandizip
PeaZip
360 压缩|360zip
好压|HaoZip
WinZip|WINZIP64
Internet Download Manager|IDMan|IDM
Free Download Manager|fdm
迅雷|Thunder|ThunderStart|Xunlei
Motrix
BitComet|BitComet_x64
qBittorrent
µTorrent|uTorrent
Transmission|transmission-qt
Deluge
JDownloader|JDownloader2
FileZilla|FileZilla Server
WinSCP
PuTTY
MobaXterm
Xshell|XshellCore
Termius
Tabby
Windows Terminal|WindowsTerminal
Windows PowerShell|powershell
GitHub Desktop|GitHubDesktop
GitKraken
Sourcetree
TortoiseGit|TGitCache
TortoiseSVN|TSVNCache
Docker Desktop|DockerDesktop|com.docker.backend
Podman Desktop
VMware Workstation|vmware|vmware-tray|vmplayer|VMware 托盘
VirtualBox|VBoxTray|Oracle VM VirtualBox
Windows Sandbox|WindowsSandbox
JetBrains Toolbox|jetbrains-toolbox
Postman
Insomnia
DBeaver
Navicat|Navicat Premium
MySQL Workbench|MySQLWorkbench
MongoDB Compass
Redis Insight|RedisInsight
Anaconda Navigator|anaconda-navigator
Tailscale|tailscale-ipn
ZeroTier|ZeroTier One|zerotier_desktop_ui
WireGuard
OpenVPN|OpenVPN Connect|openvpn-gui
AnyDesk
TeamViewer|TeamViewer_Service
RustDesk
向日葵远程控制|SunloginClient|Sunlogin|向日葵
ToDesk
Splashtop|SRManager|Splashtop Business
RealVNC|vncviewer|vncserverui
TightVNC|tvnserver
远程桌面连接|mstsc|Remote Desktop Connection
Quick Assist|QuickAssist|快速助手
Barrier
Synergy|synergy-core
Mouse Without Borders|MouseWithoutBorders
LocalSend|localsend_app
KDE Connect|kdeconnect-indicator
手机连接|PhoneExperienceHost|YourPhone|Phone Link
Intel Unison|IntelUnison
华为电脑管家|PCManagerMain|HuaweiPCManager
Screenpresso
Rufus
Ventoy|Ventoy2Disk
balenaEtcher
CrystalDiskInfo|DiskInfo64|DiskInfo32
CrystalDiskMark|DiskMark64
HWiNFO|HWiNFO64|HWiNFO32
HWMonitor|HWMonitor_x64
CPU-Z|cpuz|cpuz_x64
GPU-Z|GPUZ
AIDA64
MSI Afterburner|MSIAfterburner
RivaTuner Statistics Server|RTSS
Fan Control|FanControl
Process Explorer|procexp|procexp64
Process Lasso|ProcessGovernor
Autoruns|Autoruns64
Geek Uninstaller|geek
Revo Uninstaller|RevoUnin
Bulk Crap Uninstaller|BCUninstaller
CCleaner|CCleaner64|CCleaner Smart Cleaning
BleachBit
Dism++|Dism++x64
联想软件商店|LenovoAppStore
Umi-OCR|UmiOCR
记事本|notepad|Windows 记事本
文件资源管理器|explorer|Windows Explorer
计算器|calc|CalculatorApp
StockWebViewer
StartupTray
PixPin
PowerShell 7|pwsh
)APP"},
    {Security, LR"APP(
Windows 安全中心|SecurityHealth|SecurityHealthSystray|Windows Security|Windows Defender|msascui|msascuil|MsMpEng
火绒安全|sysdiag|hipstray|火绒安全软件|Huorong
360 安全卫士|360Tray|360安全卫士|360Safe
360 杀毒|360sd|360杀毒|360safetray
腾讯电脑管家|QQPCTray|QQPCMgr|QQPCManager|Tencent PC Manager
金山毒霸|KSafeTray|kxetray|Kingsoft Antivirus
联想电脑管家|LenovoPcManager
智量终端安全|WiseVector|WiseVector OpenHips
瑞星杀毒|RavMonD|Rising Antivirus
卡巴斯基|Kaspersky|Kaspersky Anti-Virus|Kaspersky Internet Security|avpui
ESET|ESET Security|ESET NOD32 Antivirus|egui
Bitdefender|bdagent|bduserhost
Avast|AvastUI|Avast Antivirus
AVG Antivirus|AVGUI
Avira|Avira.Systray|Avira Security
Malwarebytes|mbamtray|Malwarebytes Tray Application
McAfee|McUICnt|McAfee Security|McAfee WebAdvisor
Norton 360|Norton Security|NortonUI
Trend Micro|PccNTMon|Trend Micro Maximum Security
Sophos|Sophos UI|Sophos Endpoint Agent
F-Secure|F-Secure SAFE|fs_ui_32
Webroot|WRSA
Comodo Internet Security|cistray
ZoneAlarm|zatray
GlassWire
Portmaster|portmaster-start
Simplewall
1Password|1Password-BrowserSupport
Bitwarden
KeePass
KeePassXC
Dashlane
Enpass
LastPass|LastPass Desktop
Proton Pass|ProtonPass
RoboForm|RoboTaskBarIcon
NordPass
Yubico Authenticator|YubicoAuthenticator
VeraCrypt|VeraCryptExpander
Cryptomator
Sandboxie|SandMan|SbieCtrl
Microsoft Defender for Endpoint|MsSense
Cisco Secure Client|vpnui|Cisco AnyConnect Secure Mobility Client
FortiClient|FortiTray
GlobalProtect|PanGPA
Zscaler Client Connector|ZSATray
CrowdStrike Falcon|CSFalconService
HCL BigFix|BESClientUI
)APP"},
    {System, LR"APP(
Realtek 音频服务|RtkAudUService|RtkAudUService64|RtkAudUService32|RtkAudUService64_BG|Realtek HD Audio Universal Service|RAVCpl64|RtkNGUI64|Realtek HD Audio Manager
Intel 显卡软件|Intel® Graphics Command Center|Intel® Graphics Software|IntelGraphicsSoftware|Intel Graphics Software|igfxTray|Intel Graphics Command Center|IGCCTray|igfxEM
Intel 驱动和支持助手|Intel Driver & Support Assistant|DSATray
Intel 快速存储技术|IAStorIcon|Intel Rapid Storage Technology
Intel 无线蓝牙|Intel Wireless Bluetooth|btmshellex
Intel Killer Intelligence Center|KillerNetworkService|Killer Intelligence Center
AMD Software|RadeonSoftware|AMD Software: Adrenalin Edition|AMD Radeon Software|AMDNoiseSuppression|AMDRSServ
AMD Ryzen Master|AMD Ryzen Master UI|AMDRyzenMaster
NVIDIA App|NVIDIA GeForce Experience Backend|NVIDIA Overlay|NVIDIA Share|NvBackend|NVIDIA GeForce Experience|NVDisplay.Container|NVIDIA Container|nvcontainer|NVIDIA Control Panel|nvcplui
NVIDIA RTX Desktop Manager|nvwmi
NI 错误报告|NI Error Reporting|nierserver
罗技 G HUB|Logitech G HUB|LGHUB|LGHUB System Tray|lghub_system_tray|罗技 G HUB
Logi Options+|logioptionsplus|logioptionsplus_agent|logioptionsplus_appbroker|Logitech Options|LogiOptions
Logitech SetPoint|SetPoint
Logi Tune|LogiTune
Logitech Gaming Software|LCore
Razer Synapse|Razer Synapse 3|RazerAppEngine|Razer Synapse Service
Razer Central|Razer Central Service|RazerCentral
Razer Cortex|RazerCortex
SteelSeries GG|SteelSeriesGG|SteelSeriesEngine
Corsair iCUE|iCUE|Corsair.Service
ROCCAT Swarm|ROCCAT_Swarm
HyperX NGENUITY|NGENUITY
ASUS Armoury Crate|ArmouryCrate.UserSessionHelper|ArmouryCrate|Armoury Crate
ASUS GPU Tweak III|GPU Tweak III|GPUTweakIII
MyASUS|ASUSOptimization
ASUS Smart Gesture|AsusTPLauncher
Lenovo Vantage|LenovoVantage|LenovoVantageToolbar
Lenovo Hotkeys|LenovoUtility
Dell SupportAssist|SupportAssistAgent|SupportAssist
Dell Display Manager|DDM|DDM2
Dell Peripheral Manager|DPeM
Alienware Command Center|AWCC|AWCCService
HP Support Assistant|HPSF|HPSupportAssistant
HP Audio Switch|HPAudioSwitch
HP System Event Utility|HPSystemEventUtilityHost
OMEN Gaming Hub|OMENCommandCenter
MSI Center|MSI.CentralServer|MSI Center Service
MSI Dragon Center|Dragon Center|DragonCenter
Gigabyte Control Center|GCCTray
Acer Care Center|CareCenter
Acer Quick Access|QuickAccess
Acer NitroSense|NitroSense
Samsung Settings|SamsungSettings
Samsung Magician|SamsungMagician
Synaptics 触控板|SynTPEnh|SynTPHelper|Synaptics Pointing Device Driver
ELAN 触控板|ETDCtrl|ETDCtrlHelper|ETD Control Center
Wacom 驱动|Wacom_Tablet|WacomHost|WacomCenter|Wacom Desktop Center
绘王驱动|HuionTablet|HuionClient
XP-Pen 驱动|PenTablet|XPPenWin
Elgato Stream Deck|StreamDeck
Elgato Camera Hub|Camera Hub
Focusrite Control|FocusriteControl
Creative Sound Blaster Command|Sound Blaster Command|Creative.SBCommand
Nahimic|NahimicSvc64|NahimicSvc32|Nahimic3
Waves MaxxAudio|WavesSvc64|WavesSysSvc64|Waves MaxxAudio Service Application
Dolby DAX|DAX3API|DolbyDAX2TrayIcon
Brother Status Monitor|BrStMonW
Epson Event Manager|EEventManager
Canon IJ Scan Utility|SCANUTILITY|CNMNSST
HP Smart|HP Printer Assistant
WD Discovery|WDDiscovery
Seagate Toolkit|SeagateToolkit
NZXT CAM|NZXT CAM Helper
OpenRGB
SignalRGB|SignalRgbLauncher
ASRock Polychrome RGB|AsrPolychromeRGB
Garmin Express|GarminExpress|GarminExpressTray
Apple Mobile Device Support|AppleMobileDeviceService
Apple Software Update
VMware Tools|vmtoolsd|VMware User Process
Parallels Tools|prl_tools
)APP"}
};
} // namespace st
// clang-format on
