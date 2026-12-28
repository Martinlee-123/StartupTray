#pragma once
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <windowsx.h>
#include <ole2.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <commctrl.h>
#include <commdlg.h>
#include <dwmapi.h>
#include <shellscalingapi.h>
#include <gdiplus.h>
#include <algorithm>
#include <array>
#include <vector>
#include <string>
#include <memory>
#include <map>
#include <set>
#include <cstdint>
#include <cwctype>
#include <cstdio>
#include <cstring>

using Str = std::wstring;
using std::to_wstring;
using std::vector;
namespace st {
// Only display strings change. Source IDs, matching keys and user labels stay intact.
inline bool useEnglish = false, useTraditional = false;
inline const wchar_t* tr(const wchar_t* zh, const wchar_t* en) {
    if (useEnglish)
        return en;
    if (!useTraditional)
        return zh;
    // Convert static UI text only. Keep user labels, paths and shell filters intact.
    if (!wcscmp(zh, L"应用程序 (*.exe)"))
        return L"應用程式 (*.exe)\0*.exe\0\0";
    static std::map<Str, Str> cache;
    auto result = cache.try_emplace(zh);
    auto& text = result.first->second;
    if (result.second) {
        int n = LCMapStringEx(L"zh-TW", LCMAP_TRADITIONAL_CHINESE, zh, -1, nullptr, 0, nullptr, nullptr, 0);
        if (n > 0) {
            text.resize(n);
            if (LCMapStringEx(L"zh-TW", LCMAP_TRADITIONAL_CHINESE, zh, -1, text.data(), n, nullptr, nullptr,
                              0))
                text.resize(n - 1);
            else
                text = zh;
        } else
            text = zh;
    }
    return text.c_str();
}
inline bool systemEnglish() {
    return PRIMARYLANGID(GetUserDefaultUILanguage()) != LANG_CHINESE;
}

// Only load optional UI helpers on first use. Do not search application or user directories.
template <typename T> inline T systemExport(HMODULE module, const char* name) {
    T proc = nullptr;
    if (module) {
        auto raw = GetProcAddress(module, name);
        static_assert(sizeof(raw) == sizeof(proc));
        std::memcpy(&proc, &raw, sizeof(proc));
    }
    return proc;
}
// Do not load UI-only libraries into a tray-only session.
inline void setDwmAttribute(HWND hwnd, DWORD attr, const void* value, DWORD size) {
    using Fn = HRESULT(WINAPI*)(HWND, DWORD, const void*, DWORD);
    static const auto set = systemExport<Fn>(
        LoadLibraryExW(L"dwmapi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32), "DwmSetWindowAttribute");
    if (set)
        set(hwnd, attr, value, size);
}
constexpr wchar_t appName[] = L"StartupTray";
constexpr wchar_t runKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t approved[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\";
enum Source { User, Personal, Machine, Machine32, Shared };
inline bool all(Source s) {
    return s >= Machine;
}
inline bool folder(Source s) {
    return s == Personal || s == Shared;
}
#ifdef STARTUPTRAY_TEST
inline HKEY testRoot = nullptr;
inline Str testFolder;
#endif
inline HKEY hive(Source s) {
#ifdef STARTUPTRAY_TEST
    if (testRoot)
        return testRoot;
#endif
    return all(s) ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER;
}
inline Str approval(Source s) {
    return Str(approved) + (folder(s) ? L"StartupFolder" : s == Machine32 ? L"Run32" : L"Run");
}
inline Str label(Source s) {
    const wchar_t* names[] = {tr(L"注册表 · 个人", L"Registry · Current user"),
                              tr(L"启动文件夹 · 个人", L"Startup folder · Current user"),
                              tr(L"注册表 · 全部用户", L"Registry · All users"),
                              tr(L"32 位 · 全部用户", L"32-bit registry · All users"),
                              tr(L"启动文件夹 · 公共", L"Startup folder · All users")};
    return names[s];
}
inline Str cardSource(Source s) {
    const wchar_t* names[] = {tr(L"个人 · 注册表", L"User · Reg"), tr(L"个人 · 文件夹", L"User · Folder"),
                              tr(L"全局 · 注册表", L"All · Reg"), tr(L"全局 · 32 位", L"All · 32-bit"),
                              tr(L"公共 · 文件夹", L"All · Folder")};
    return names[s];
}
inline Str lower(Str s) {
    if (!s.empty())
        CharLowerBuffW(s.data(), DWORD(s.size()));
    return s;
}
inline Str trim(Str s) {
    auto m = s.find_first_not_of(L" \r\n\t");
    return m == Str::npos ? L"" : s.substr(m, s.find_last_not_of(L" \r\n\t") - m + 1);
}
inline Str clean(Str s) {
    for (auto& c : s)
        if (c < 32 || (c >= 0x202a && c <= 0x202e) || (c >= 0x2066 && c <= 0x2069))
            c = L' ';
    return trim(s);
}
inline Str base(const Str& s) {
    auto p = s.find_last_of(L"\\/");
    return p == Str::npos ? s : s.substr(p + 1);
}
inline Str stem(const Str& s) {
    auto x = base(s);
    return x.substr(0, x.find_last_of(L'.'));
}
inline Str extension(const Str& s) {
    auto p = s.find_last_of(L'.');
    return p == Str::npos ? L"" : lower(s.substr(p));
}
// Only used before first interactive display in a tray-only session.
inline thread_local std::array<Str, 3> startupPaths;
inline const KNOWNFOLDERID* const startupIds[] = {&FOLDERID_LocalAppData, &FOLDERID_Startup,
                                                  &FOLDERID_CommonStartup};
inline Str shellPath(REFKNOWNFOLDERID id) {
    PWSTR p = nullptr;
    Str path;
    if (SUCCEEDED(SHGetKnownFolderPath(id, KF_FLAG_DONT_VERIFY, nullptr, &p)) && p)
        path = p;
    CoTaskMemFree(p);
    return path;
}
inline Str known(REFKNOWNFOLDERID id) {
#ifdef STARTUPTRAY_TEST
    if (testRoot && IsEqualGUID(id, FOLDERID_Startup))
        return testFolder;
#endif
    for (size_t i = 0; i < startupPaths.size(); ++i)
        if (!startupPaths[i].empty() && IsEqualGUID(id, *startupIds[i]))
            return startupPaths[i];
    return shellPath(id);
}
inline Str exePath() {
    wchar_t b[32768] = {};
    DWORD n = GetModuleFileNameW(nullptr, b, 32768);
    return n && n < 32768 ? Str(b) : L"";
}
inline bool local(const Str& p) {
    if (p.size() < 3 || !iswalpha(p[0]) || p[1] != L':' || p[2] != L'\\' || p.find(L':', 2) != Str::npos)
        return false;
    UINT type = GetDriveTypeW(p.substr(0, 3).c_str());
    return type == DRIVE_FIXED || type == DRIVE_REMOVABLE || type == DRIVE_RAMDISK;
}
inline Str executable(Str cmd) {
    cmd = trim(cmd);
    if (cmd.empty())
        return {};
    if (cmd[0] == L'"') {
        auto end = cmd.find(L'"', 1);
        if (end == Str::npos)
            return {};
        cmd = cmd.substr(1, end - 1);
    } else {
        auto l = lower(cmd);
        auto end = l.find(L".exe");
        if (end != Str::npos && (l.size() == end + 4 || iswspace(l[end + 4])))
            cmd.resize(end + 4);
        else
            cmd = cmd.substr(0, cmd.find_first_of(L" \t"));
    }
    wchar_t b[32768];
    DWORD n = ExpandEnvironmentStringsW(cmd.c_str(), b, 32768);
    return n && n <= 32768 ? b : Str{};
}
inline Str shortcutTarget(const Str& path, Str* arguments = nullptr) {
    if (arguments)
        *arguments = L"?";
    if (extension(path) != L".lnk" || !local(path))
        return path;
    IShellLinkW* link = nullptr;
    IPersistFile* file = nullptr;
    Str result;
    if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&link)))) {
        if (SUCCEEDED(link->QueryInterface(IID_PPV_ARGS(&file)))) {
            // Do not resolve missing targets, run an application or use the shortcut's icon location.
            if (SUCCEEDED(file->Load(path.c_str(), STGM_READ))) {
                wchar_t b[32768] = {};
                if (link->GetPath(b, 32768, nullptr, SLGP_RAWPATH) == S_OK)
                    result = b;
                if (arguments && SUCCEEDED(link->GetArguments(b, 32768)))
                    *arguments = b;
            }
            file->Release();
        }
        link->Release();
    }
    return result.empty() ? path : result;
}

struct Key {
    HKEY h = nullptr;
    Key() = default;
    Key(const Key&) = delete;
    ~Key() {
        if (h)
            RegCloseKey(h);
    }
};
struct Approval {
    // A missing value, an unreadable value and an explicitly enabled value have different undo semantics.
    enum class Kind { Absent, Binary, Invalid } kind = Kind::Absent;
    std::array<BYTE, 12> bytes{};
    static Approval invalid() {
        Approval a;
        a.kind = Kind::Invalid;
        return a;
    }
    static Approval from(const BYTE* b, DWORD n, DWORD type) {
        if (n != 12 || type != REG_BINARY)
            return invalid();
        Approval a;
        a.kind = Kind::Binary;
        std::memcpy(a.bytes.data(), b, 12);
        return a;
    }
    bool known() const {
        if (kind != Kind::Binary)
            return kind == Kind::Absent;
        const auto& b = bytes;
        return !b[1] && !b[2] && !b[3] && (b[0] == 2 || b[0] == 3 || b[0] == 6 || b[0] == 7);
    }
    bool enabled() const { return known() && !(bytes[0] & 1); }
    bool operator==(const Approval& b) const { return kind == b.kind && bytes == b.bytes; }
    Approval flip() const {
        if (!known())
            return invalid();
        Approval a;
        a.kind = Kind::Binary;
        a.bytes[0] = kind == Kind::Absent ? 3 : bytes[0] ^ 1;
        if (!a.enabled()) {
            FILETIME t;
            GetSystemTimeAsFileTime(&t);
            std::memcpy(a.bytes.data() + 4, &t, sizeof(t));
        }
        return a;
    }
};
inline Approval getApproval(Source src, const Str& value) {
    Key k;
    LONG e = RegOpenKeyExW(hive(src), approval(src).c_str(), 0, KEY_QUERY_VALUE | KEY_WOW64_64KEY, &k.h);
    if (e == ERROR_FILE_NOT_FOUND)
        return {};
    if (e != ERROR_SUCCESS)
        return Approval::invalid();
    DWORD type = 0, n = 12;
    BYTE buf[12] = {};
    e = RegQueryValueExW(k.h, value.c_str(), nullptr, &type, buf, &n);
    if (e == ERROR_FILE_NOT_FOUND)
        return {};
    return e == ERROR_SUCCESS ? Approval::from(buf, n, type) : Approval::invalid();
}
struct AppIdentity {
    Str target, product, description, vendor, original;
};
struct Entry {
    Source src = User;
    Str name, cmd, display, stamp;
    Approval state;
    AppIdentity identity;
    Str id() const { return to_wstring(src) + L"|" + lower(name); }
    bool protectedItem() const {
        // Guard core Windows components even if their category is changed manually.
        static const std::set<Str> core = {L"securityhealth",
                                           L"securityhealthsystray",
                                           L"securityhealthservice",
                                           L"windowsdefender",
                                           L"msascui",
                                           L"msascuil",
                                           L"msmpeng",
                                           L"nissrv",
                                           L"mssense",
                                           L"smartscreen",
                                           L"windows 安全中心",
                                           L"windows security",
                                           L"windows defender",
                                           L"ctfmon",
                                           L"userinit",
                                           L"winlogon",
                                           L"lsass",
                                           L"csrss",
                                           L"services",
                                           L"wininit"};
        auto match = [](Str value) {
            value = lower(trim(base(value)));
            if (extension(value) == L".lnk")
                value = stem(value);
            if (extension(value) == L".exe")
                value = stem(value);
            return core.count(value) != 0;
        };
        return match(name) ||
               match(!identity.target.empty() ? identity.target : (folder(src) ? cmd : executable(cmd)));
    }
    bool writable() const { return !name.empty() && state.known() && !protectedItem(); }
    bool sameSource(const Entry& o) const {
        return src == o.src && name == o.name && cmd == o.cmd && stamp == o.stamp;
    }
};
struct Inventory {
    vector<Entry> entries;
    vector<Str> issues;
    DWORD incomplete = 0, denied = 0;
    std::array<DWORD, 5> sourceError{};
    const Entry* find(const Str& id) const {
        for (const auto& x : entries)
            if (x.id() == id)
                return &x;
        return nullptr;
    }
};
inline Str fileStamp(const WIN32_FILE_ATTRIBUTE_DATA& d) {
    return to_wstring(d.ftLastWriteTime.dwHighDateTime) + L"/" + to_wstring(d.ftLastWriteTime.dwLowDateTime) +
           L"/" + to_wstring(d.nFileSizeHigh) + L"/" + to_wstring(d.nFileSizeLow) + L"/" +
           to_wstring(d.ftCreationTime.dwHighDateTime) + L"/" + to_wstring(d.ftCreationTime.dwLowDateTime);
}
inline Str fileStamp(const Str& path) {
    WIN32_FILE_ATTRIBUTE_DATA d{};
    return GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &d) ? fileStamp(d) : L"";
}
inline void scanSource(Inventory& out, Source src) {
    auto issue = [&](LONG e) {
        out.incomplete |= 1u << src;
        if (!out.sourceError[src] || e == ERROR_ACCESS_DENIED)
            out.sourceError[src] = e;
        if (e == ERROR_ACCESS_DENIED)
            out.denied |= 1u << src;
        out.issues.push_back(label(src) + L"  (" + to_wstring(e) + L")");
    };
    auto add = [&](Entry a) {
        a.state = getApproval(src, a.name);
        a.display = clean(a.display);
        if (a.display.empty())
            a.display = tr(L"未命名应用", L"Unnamed app");
        out.entries.push_back(std::move(a));
    };
    if (folder(src)) {
        Str dir = known(src == Personal ? FOLDERID_Startup : FOLDERID_CommonStartup);
        if (dir.empty()) {
            issue(ERROR_PATH_NOT_FOUND);
            return;
        }
        WIN32_FIND_DATAW f = {};
        HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &f);
        if (h == INVALID_HANDLE_VALUE) {
            DWORD ec = GetLastError();
            if (ec != ERROR_FILE_NOT_FOUND && ec != ERROR_PATH_NOT_FOUND)
                issue(ec);
            return;
        }
        do {
            if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                continue;
            Str name = f.cFileName, ext = extension(name);
            if (lower(name) == L"desktop.ini" || ext == L".tmp" || ext == L".bak" || ext == L".disabled")
                continue;
            Str path = dir + L"\\" + name;
            Str tag = fileStamp(path);
            if (tag.empty()) {
                issue(ERROR_READ_FAULT);
                continue;
            }
            add({src, name, path, (ext == L".lnk" || ext == L".exe") ? stem(name) : name, tag});
        } while (FindNextFileW(h, &f));
        DWORD ec = GetLastError();
        FindClose(h);
        if (ec != ERROR_NO_MORE_FILES)
            issue(ec);
        return;
    }
    Key k;
    LONG err = RegOpenKeyExW(hive(src), runKey, 0,
                             KEY_QUERY_VALUE | (src == Machine32 ? KEY_WOW64_32KEY : KEY_WOW64_64KEY), &k.h);
    if (err == ERROR_FILE_NOT_FOUND)
        return;
    if (err != ERROR_SUCCESS) {
        issue(err);
        return;
    }
    // Use small buffers for ordinary values, then retry the same index at the original limits.
    vector<wchar_t> name(256), buf(1025);
    for (DWORD i = 0;; ++i) {
        DWORD n, sz, ty = 0;
        auto readValue = [&]() {
            n = DWORD(name.size());
            sz = DWORD((buf.size() - 1) * sizeof(wchar_t));
            return RegEnumValueW(k.h, i, name.data(), &n, nullptr, &ty, reinterpret_cast<BYTE*>(buf.data()),
                                 &sz);
        };
        err = readValue();
        if (err == ERROR_MORE_DATA && name.size() < 16384) {
            name.resize(16384);
            buf.resize(32769);
            err = readValue();
        }
        if (err == ERROR_NO_MORE_ITEMS)
            break;
        if (err == ERROR_MORE_DATA) {
            issue(err);
            continue;
        }
        if (err) {
            issue(err);
            break;
        }
        if (!n || (ty != REG_SZ && ty != REG_EXPAND_SZ) || sz % 2 || sz < 2)
            continue;
        buf[sz / 2] = 0;
        Str cmd(buf.data()), key(name.data(), n);
        if (trim(cmd).empty() || cmd.size() + 1 < sz / 2)
            continue;
        Str title = key;
        if (key.size() > 35 || key[0] == L'{') {
            auto file = executable(cmd);
            if (extension(file) == L".exe")
                title = stem(file);
        }
        add({src, key, cmd, title, to_wstring(ty)});
    }
}
inline Inventory scan(bool machineOnly = false) {
    Inventory out;
    for (auto s : {User, Personal, Machine, Machine32, Shared})
        if (!machineOnly || all(s))
            scanSource(out, s);
    // Path checks are relatively expensive. Evaluate eligibility once per entry.
    std::array<vector<Entry>, 4> lanes;
    for (auto& item : out.entries) {
        int lane = (item.writable() ? 0 : 2) + (all(item.src) ? 1 : 0);
        lanes[lane].push_back(std::move(item));
    }
    out.entries.clear();
    for (auto& lane : lanes) {
        std::stable_sort(lane.begin(), lane.end(), [](const Entry& a, const Entry& b) {
            return StrCmpLogicalW(a.display.c_str(), b.display.c_str()) < 0;
        });
        for (auto& entry : lane)
            out.entries.push_back(std::move(entry));
    }
    return out;
}
inline bool transition(const Approval& from, const Approval& to) {
    if (!from.known() || !to.known() || from.enabled() == to.enabled())
        return false;
    auto family = [](const Approval& a) {
        return a.kind == Approval::Kind::Absent ? 2 : (a.bytes[0] & 0xfe);
    };
    return family(from) == family(to);
}
inline DWORD validChange(const Entry* now, const Entry& seen, const Approval& to) {
    if (!now || !now->sameSource(seen) || !(now->state == seen.state))
        return ERROR_REVISION_MISMATCH;
    if (!seen.writable() || !now->writable() || !transition(now->state, to))
        return ERROR_NOT_SUPPORTED;
    return ERROR_SUCCESS;
}
inline DWORD writeApproval(const Entry& seen, const Approval& to) {
#ifdef STARTUPTRAY_TEST
    if (!testRoot || testRoot == HKEY_CURRENT_USER || testRoot == HKEY_LOCAL_MACHINE)
        return ERROR_ACCESS_DENIED;
#endif
    Inventory current;
    scanSource(current, seen.src);
    if (!current.issues.empty())
        return ERROR_READ_FAULT;
    // Recheck shortcut targets here as well, including in the elevated helper.
    if (folder(seen.src) && extension(seen.cmd) == L".lnk") {
        for (auto& candidate : current.entries)
            if (candidate.id() == seen.id()) {
                auto attrs = GetFileAttributesW(candidate.cmd.c_str());
                if (attrs == INVALID_FILE_ATTRIBUTES ||
                    (attrs & (FILE_ATTRIBUTE_OFFLINE | FILE_ATTRIBUTE_REPARSE_POINT)))
                    return ERROR_NOT_SUPPORTED;
                candidate.identity.target = shortcutTarget(candidate.cmd);
                if (candidate.identity.target == candidate.cmd)
                    return ERROR_NOT_SUPPORTED;
            }
    }
    if (DWORD e = validChange(current.find(seen.id()), seen, to))
        return e;
    Key k;
    LONG ec;
    const Str path = approval(seen.src);
    const auto mode = KEY_SET_VALUE | KEY_QUERY_VALUE | KEY_WOW64_64KEY;
    if (seen.state.kind == Approval::Kind::Absent)
        ec = RegCreateKeyExW(hive(seen.src), path.c_str(), 0, nullptr, 0, mode, nullptr, &k.h, nullptr);
    else
        ec = RegOpenKeyExW(hive(seen.src), path.c_str(), 0, mode, &k.h);
    if (ec)
        return ec;
    if (!(getApproval(seen.src, seen.name) == seen.state))
        return ERROR_REVISION_MISMATCH;
    // The only registry writes in the program. Run commands are never edited.
    if (to.kind == Approval::Kind::Absent)
        ec = RegDeleteValueW(k.h, seen.name.c_str());
    else
        ec = RegSetValueExW(k.h, seen.name.c_str(), 0, REG_BINARY, to.bytes.data(), 12);
    if (ec)
        return ec;
    return getApproval(seen.src, seen.name) == to ? ERROR_SUCCESS : ERROR_WRITE_FAULT;
}

inline Str encode(const Approval& a) {
    if (a.kind == Approval::Kind::Absent)
        return L"none";
    const wchar_t* hexd = L"0123456789abcdef";
    Str s;
    for (auto b : a.bytes) {
        s += hexd[b >> 4];
        s += hexd[b & 15];
    }
    return s;
}
inline Approval decode(const Str& s) {
    if (s == L"none")
        return {};
    if (s.size() != 24)
        return Approval::invalid();
    Approval a;
    a.kind = Approval::Kind::Binary;
    for (size_t i = 0; i < s.size(); i++) {
        size_t h = Str(L"0123456789abcdef").find(s[i]);
        if (h == Str::npos)
            return Approval::invalid();
        a.bytes[i / 2] = BYTE((a.bytes[i / 2] << 4) | BYTE(h));
    }
    return a;
}
// The identifier is only a lookup hint. No paths or commands from the caller are executed.
// An elevated process rescans the machine entries and shows its own confirmation.
inline Str lookup(const Entry& e) {
    uint64_t n = 14695981039346656037ULL;
    for (auto ch : e.id() + L"|" + e.cmd + L"|" + e.stamp)
        n = (n ^ uint16_t(ch)) * 1099511628211ULL;
    return to_wstring(n);
}
inline bool elevated() {
    HANDLE h = nullptr;
    TOKEN_ELEVATION el{};
    DWORD n;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &h))
        return false;
    BOOL ok = GetTokenInformation(h, TokenElevation, &el, sizeof(el), &n);
    CloseHandle(h);
    return ok && el.TokenIsElevated;
}
inline DWORD machineOperation(const Str& id, const Str& before, const Str& after) {
    if (!elevated())
        return ERROR_ELEVATION_REQUIRED;
    const Inventory db = scan(true);
    const Entry* pick = nullptr;
    for (const auto& e : db.entries)
        if (lookup(e) == id) {
            if (pick)
                return ERROR_DUP_NAME;
            pick = &e;
        }
    const auto dest = decode(after);
    if (!pick || !(pick->state == decode(before)))
        return ERROR_REVISION_MISMATCH;
    if (DWORD rc = validChange(pick, *pick, dest))
        return rc;
    Str prompt = Str(tr(L"确定为全部用户", L"")) +
                 (dest.enabled() ? tr(L"开启", L"Enable") : tr(L"关闭", L"Disable")) +
                 tr(L"以下启动项？\n\n", L" this startup item for all users?\n\n") +
                 clean(pick->name).substr(0, 160) + L"\n" + label(pick->src) + L"\n" +
                 clean(folder(pick->src) ? pick->cmd : executable(pick->cmd)).substr(0, 320) +
                 tr(L"\n\n此操作影响所有用户的下次登录。更改安全软件或驱动组件可能影响防护和设备功能。",
                    L"\n\nThis affects every user's next sign-in. Changing security or driver components may "
                    L"affect protection or device functionality.");
    if (MessageBoxW(nullptr, prompt.c_str(),
                    tr(L"StartupTray · 管理员确认", L"StartupTray · Administrator confirmation"),
                    MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION | MB_SETFOREGROUND) != IDYES)
        return ERROR_CANCELLED;
    return writeApproval(*pick, dest);
}
inline DWORD change(HWND owner, const Entry& e, const Approval& target) {
#ifdef STARTUPTRAY_TEST
    if (all(e.src))
        return ERROR_ACCESS_DENIED;
#endif
    if (!all(e.src))
        return writeApproval(e, target);
    if (elevated())
        return machineOperation(lookup(e), encode(e.state), encode(target));
    const Str cmd = L"--machine " + lookup(e) + L" " + encode(e.state) + L" " + encode(target) +
                    tr(L" zh", L" en"),
              self = exePath();
    SHELLEXECUTEINFOW sx = {sizeof(sx)};
    sx.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;
    sx.hwnd = owner;
    sx.lpVerb = L"runas";
    sx.lpFile = self.c_str();
    sx.lpParameters = cmd.c_str();
    sx.nShow = SW_SHOWNORMAL;
    if (!ShellExecuteExW(&sx))
        return GetLastError();
    if (!sx.hProcess)
        return ERROR_OPEN_FAILED;
    EnableWindow(owner, FALSE);
    for (;;) {
        DWORD w = MsgWaitForMultipleObjects(1, &sx.hProcess, FALSE, INFINITE, QS_ALLINPUT);
        if (w != WAIT_OBJECT_0 + 1)
            break;
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                PostQuitMessage(int(msg.wParam));
                break;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    DWORD code = ERROR_GEN_FAILURE;
    GetExitCodeProcess(sx.hProcess, &code);
    CloseHandle(sx.hProcess);
    EnableWindow(owner, TRUE);
    SetForegroundWindow(owner);
    if (!code && !(getApproval(e.src, e.name) == target))
        return ERROR_WRITE_FAULT;
    return code;
}
} // namespace st
