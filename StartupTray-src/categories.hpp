#pragma once
#include "identity.hpp"
namespace st {
enum Category : int {
    Office,
    Social,
    Assistant,
    Cloud,
    Browser,
    Play,
    Media,
    Utility,
    Security,
    System,
    Unsorted,
    BuiltinCount,
    CategoryCount = BuiltinCount + 25
};
// Stable wire codes. The original 0..6 categories keep their v0.3/v0.4 IDs.
// 'n' and 'o' are separately reserved for labels and ordering.
inline constexpr wchar_t categoryCodes[] = L"07128394A56BCDEFGHIJKLMNOPQRSTUVWXYZ";
static_assert(std::size(categoryCodes) == CategoryCount + 1);
inline int decodeGroup(wchar_t code) {
    auto it = std::find(categoryCodes, categoryCodes + CategoryCount, code);
    return it == categoryCodes + CategoryCount ? -1 : int(it - categoryCodes);
}
inline Str groupLabel(int group, bool english = useEnglish) {
    const wchar_t* names[] = {
        (english ? L"Productivity" : L"办公学习"), (english ? L"Social" : L"社交通讯"),
        (english ? L"AI tools" : L"AI 工具"),      (english ? L"Cloud sync" : L"云盘同步"),
        (english ? L"Browsers" : L"浏览器"),       (english ? L"Games" : L"游戏娱乐"),
        (english ? L"Media" : L"影音媒体"),        (english ? L"Utilities" : L"实用工具"),
        (english ? L"Security" : L"安全防护"),     (english ? L"Drivers" : L"系统驱动"),
        (english ? L"Review" : L"待确认")};
    return group >= 0 && group < BuiltinCount ? names[group] : (english ? L"All apps" : L"全部应用");
}
} // namespace st
#include "catalog.hpp"
namespace st {
struct CategoryRule {
    Category group = Unsorted;
    Str title;
    Str reason = tr(L"暂无可靠匹配", L"No reliable match");
};
inline Str normalized(Str s) {
    s = lower(trim(s));
    // Do not strip arbitrary punctuation or match command arguments.
    for (auto suffix : {L".lnk", L".exe"}) {
        if (s.size() > 4 && s.compare(s.size() - 4, 4, suffix) == 0)
            s.resize(s.size() - 4);
    }
    return s;
}
struct AppDictionary {
    struct App {
        Category group;
        Str title;
    };
    vector<App> programs;
    std::map<Str, size_t> index;
    size_t conflicts = 0;
    AppDictionary() {
        for (const auto& section : catalog) {
            Str rows = section.records;
            for (size_t start = 0; start < rows.size();) {
                auto end = rows.find(L'\n', start);
                Str row = trim(rows.substr(start, end - start));
                start = (end == Str::npos ? rows.size() : end + 1);
                if (row.empty())
                    continue;
                auto id = programs.size();
                programs.push_back({section.group, row.substr(0, row.find(L'|'))});
                for (size_t pos = 0; pos < row.size();) {
                    auto stop = row.find(L'|', pos);
                    auto key = normalized(row.substr(pos, stop - pos));
                    auto pair = index.emplace(key, id);
                    if (key.empty() || (!pair.second && pair.first->second != id))
                        ++conflicts;
                    if (stop == Str::npos)
                        break;
                    pos = stop + 1;
                }
            }
        }
    }
    CategoryRule find(const Str& s, const wchar_t* reason) const {
        if (s.empty())
            return {};
        auto key = normalized(s);
        auto it = index.find(key);
        if (it != index.end()) {
            const auto& a = programs[it->second];
            return {a.group, a.title, reason};
        }
        if (key.rfind(L"microsoftedgeautolaunch_", 0) == 0)
            return {Browser, L"Microsoft Edge", reason};
        if (key.rfind(L"googlechromeautolaunch_", 0) == 0)
            return {Browser, L"Google Chrome", reason};
        if (key.rfind(L"quarkupdatertaskuser", 0) == 0)
            return {Browser, tr(L"夸克更新程序", L"Quark Updater"), reason};
        if (key.rfind(L"startuptray-v", 0) == 0)
            return {Utility, L"StartupTray", reason};
        return {};
    }
};
inline const AppDictionary& dictionary() {
    static const AppDictionary d;
    return d;
}
inline CategoryRule classify(const Entry& e) {
    const auto& dict = dictionary();
    const auto& meta = e.identity;
    auto name = dict.find(e.name, tr(L"启动项名称", L"Startup name"));
    Str path = meta.target.empty() ? (folder(e.src) ? e.cmd : executable(e.cmd)) : meta.target;
    if (extension(path) != L".exe")
        return name;
    Str file = lower(base(path));
    for (auto host :
         {L"cmd.exe", L"wscript.exe", L"cscript.exe", L"rundll32.exe", L"powershell.exe", L"pwsh.exe",
          L"explorer.exe", L"mshta.exe", L"python.exe", L"pythonw.exe", L"javaw.exe"})
        if (file == host) {
            auto hostApp = dict.find(file, tr(L"程序文件名", L"Executable name"));
            if (hostApp.group != Unsorted && name.title == hostApp.title)
                return name;
            return {Unsorted, L"",
                    tr(L"通用宿主程序，需确认实际用途", L"Generic host. Check the actual target.")};
        }
    auto program =
        dict.find(file, folder(e.src) ? tr(L"启动文件或快捷方式目标", L"Startup file or link target")
                                      : tr(L"程序文件名", L"Executable name"));
    auto product = dict.find(meta.product, tr(L"文件产品名", L"Product name"));
    auto original = dict.find(meta.original, tr(L"原始文件名", L"Original filename"));
    auto description = dict.find(meta.description, tr(L"文件描述", L"File description"));
    CategoryRule best;
    for (auto hit : {program, product, original, name, description}) {
        if (hit.group == Unsorted)
            continue;
        if (best.group == Unsorted)
            best = hit;
        else if (hit.group != best.group)
            return {Unsorted, L"", tr(L"名称与文件信息不一致", L"Name and file metadata disagree")};
    }
    if (best.group != Unsorted)
        return best;
    // Match full directory segments only, never loose substrings or arguments.
    Str dir = lower(path.substr(0, path.find_last_of(L"\\/")));
    std::replace(dir.begin(), dir.end(), L'/', L'\\');
    dir += L'\\';
    if (dir.size() >= 3 && dir[1] == L':' && dir[2] == L'\\') {
        struct PathRule {
            const wchar_t* token;
            Category group;
        };
        static const PathRule rules[] = {{L"\\steamapps\\common\\", Play},
                                         {L"\\steamlibrary\\", Play},
                                         {L"\\riot games\\", Play},
                                         {L"\\epic games\\", Play},
                                         {L"\\ubisoft\\ubisoft game launcher\\", Play},
                                         {L"\\netease\\cloudmusic\\", Media},
                                         {L"\\tencent\\qqmusic\\", Media},
                                         {L"\\adobe\\adobe creative cloud\\", Media},
                                         {L"\\microsoft office\\", Office},
                                         {L"\\kingsoft\\wps office\\", Office},
                                         {L"\\jetbrains\\", Office},
                                         {L"\\tencent\\wechat\\", Social},
                                         {L"\\tencent\\weixin\\", Social},
                                         {L"\\tencent\\qqnt\\", Social},
                                         {L"\\bytedance\\feishu\\", Social},
                                         {L"\\dingtalk\\", Social},
                                         {L"\\google\\chrome\\application\\", Browser},
                                         {L"\\microsoft\\edge\\application\\", Browser},
                                         {L"\\mozilla firefox\\", Browser},
                                         {L"\\bravesoftware\\brave-browser\\", Browser},
                                         {L"\\microsoft onedrive\\", Cloud},
                                         {L"\\google\\drive file stream\\", Cloud},
                                         {L"\\dropbox\\client\\", Cloud},
                                         {L"\\baidunetdisk\\", Cloud},
                                         {L"\\nvidia corporation\\", System},
                                         {L"\\realtek\\", System},
                                         {L"\\amd\\cnext\\", System},
                                         {L"\\intel\\graphics\\", System},
                                         {L"\\logitech\\", System},
                                         {L"\\windows defender\\", Security},
                                         {L"\\huorong\\", Security},
                                         {L"\\360safe\\", Security},
                                         {L"\\kaspersky lab\\", Security},
                                         {L"\\openai\\chatgpt\\", Assistant},
                                         {L"\\cherry studio\\", Assistant},
                                         {L"\\ollama\\", Assistant},
                                         {L"\\anthropicclaude\\", Assistant},
                                         {L"\\microsoft powertoys\\", Utility},
                                         {L"\\vmware\\", Utility}};
        for (auto& rule : rules)
            if (dir.find(rule.token) != Str::npos)
                return {rule.group, L"", tr(L"安装目录", L"Installation folder")};
        // A product directory beneath a known install root may identify a generic updater.
        if (dir.find(L"\\program files\\") != Str::npos ||
            dir.find(L"\\program files (x86)\\") != Str::npos ||
            dir.find(L"\\appdata\\local\\") != Str::npos || dir.find(L"\\appdata\\roaming\\") != Str::npos) {
            for (int depth = 0; depth < 3 && dir.size() > 3; ++depth) {
                dir.pop_back();
                auto pos = dir.find_last_of(L'\\');
                if (pos == Str::npos)
                    break;
                auto parent = dict.find(dir.substr(pos + 1), tr(L"应用目录", L"App folder"));
                if (parent.group != Unsorted)
                    return {parent.group, L"", parent.reason};
                dir.resize(pos + 1);
            }
        }
    }
    Str desc = lower(meta.description);
    auto has = [&](const wchar_t* text) { return desc.find(text) != Str::npos; };
    if (has(L"antivirus") || has(L"anti-virus") || has(L"endpoint protection") || has(L"防病毒"))
        return {Security, L"", tr(L"文件描述", L"File description")};
    if (has(L"audio driver") || has(L"graphics driver") || has(L"audio universal service") ||
        has(L"显卡驱动") || has(L"声卡驱动"))
        return {System, L"", tr(L"文件描述", L"File description")};
    if (has(L"cloud sync") || has(L"云盘同步"))
        return {Cloud, L"", tr(L"文件描述", L"File description")};
    if (has(L"web browser") || has(L"网页浏览器"))
        return {Browser, L"", tr(L"文件描述", L"File description")};
    if (has(L"media player") || has(L"music player") || has(L"音乐播放器"))
        return {Media, L"", tr(L"文件描述", L"File description")};
    auto vendor = lower(trim(meta.vendor));
    static const std::map<Str, Category> companies = {{L"realtek semiconductor corp.", System},
                                                      {L"realtek semiconductor corp", System},
                                                      {L"realtek semiconductor corporation", System},
                                                      {L"realtek", System},
                                                      {L"nvidia corporation", System},
                                                      {L"advanced micro devices, inc.", System},
                                                      {L"synaptics incorporated", System},
                                                      {L"wacom co., ltd.", System},
                                                      {L"logitech inc.", System},
                                                      {L"valve corporation", Play},
                                                      {L"riot games, inc.", Play},
                                                      {L"epic games, inc.", Play},
                                                      {L"discord inc.", Social},
                                                      {L"zoom video communications, inc.", Social},
                                                      {L"dropbox, inc.", Cloud},
                                                      {L"spotify ab", Media},
                                                      {L"videolan", Media},
                                                      {L"malwarebytes", Security},
                                                      {L"eset, spol. s r.o.", Security},
                                                      {L"ao kaspersky lab", Security},
                                                      {L"anthropic, pbc", Assistant},
                                                      {L"openai, l.l.c.", Assistant},
                                                      {L"openai", Assistant}};
    auto it = companies.find(vendor);
    if (it != companies.end())
        return {it->second, L"", tr(L"文件厂商", L"Publisher metadata")};
    return {};
}
inline Str friendlyName(const Entry& e) {
    auto rule = classify(e);
    if (rule.title.empty())
        return e.display;
    if (normalized(e.name) == L"发送到 onenote" || normalized(e.name) == L"onenotem")
        return tr(L"发送到 OneNote", L"Send to OneNote");
    if (normalized(e.name) == L"vmware-tray")
        return tr(L"VMware 托盘", L"VMware Tray");
    if (useEnglish) {
        // Translate known display names, leaving the real file and its catalog identity unchanged.
        static const std::map<Str, Str> names = {
            {L"微信", L"WeChat"},
            {L"企业微信", L"WeCom"},
            {L"腾讯会议", L"Tencent Meeting"},
            {L"钉钉", L"DingTalk"},
            {L"飞书", L"Feishu"},
            {L"百度网盘", L"Baidu Netdisk"},
            {L"网易云音乐", L"NetEase Cloud Music"},
            {L"QQ 音乐", L"QQ Music"},
            {L"文件资源管理器", L"File Explorer"},
            {L"媒体播放器", L"Media Player"},
            {L"记事本", L"Notepad"},
            {L"手机连接", L"Phone Link"},
            {L"计算器", L"Calculator"},
            {L"远程桌面连接", L"Remote Desktop"},
            {L"Windows 安全中心", L"Windows Security"},
            {L"Intel 显卡软件", L"Intel Graphics Software"},
            {L"Realtek 音频服务", L"Realtek Audio Service"},
            {L"罗技 G HUB", L"Logitech G HUB"},
            {L"Intel 驱动和支持助手", L"Intel Driver & Support Assistant"},
            {L"Intel 快速存储技术", L"Intel Rapid Storage"},
            {L"Intel 无线蓝牙", L"Intel Wireless Bluetooth"},
            {L"Synaptics 触控板", L"Synaptics TouchPad"},
            {L"ELAN 触控板", L"ELAN Touchpad"},
            {L"Wacom 驱动", L"Wacom Driver"},
            {L"XP-Pen 驱动", L"XP-Pen Driver"}};
        auto it = names.find(rule.title);
        if (it != names.end())
            return it->second;
    }
    return rule.title;
}
} // namespace st
