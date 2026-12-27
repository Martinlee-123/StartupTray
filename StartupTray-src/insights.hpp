#pragma once
#include "model.hpp"
namespace st {
enum class Health { Present, Missing, Unverified };
inline Str appPath(const Entry& e) {
    if (!e.identity.target.empty())
        return e.identity.target;
    return folder(e.src) ? e.cmd : executable(e.cmd);
}
inline bool plainDrive(const Str& p) {
    return p.size() > 3 && iswalpha(p[0]) && p[1] == L':' && p[2] == L'\\' &&
           p.find_first_of(L"%/?:*\"<>|", 2) == Str::npos && p.find(L"\\..\\") == Str::npos &&
           GetDriveTypeW(p.substr(0, 3).c_str()) == DRIVE_FIXED;
}
inline Health healthOf(const Entry& e, bool demo) {
    if (demo)
        return e.name == L"Example Notes" ? Health::Missing : Health::Present;
    const Str path = appPath(e);
    if (extension(path) != L".exe" || !plainDrive(path))
        return Health::Unverified;
    // Do not infer an uninstall from an offline drive or a junction to an inaccessible location.
    for (size_t i = path.find(L'\\', 3); i != Str::npos; i = path.find(L'\\', i + 1)) {
        auto a = GetFileAttributesW(path.substr(0, i).c_str());
        if (a == INVALID_FILE_ATTRIBUTES) {
            DWORD rc = GetLastError();
            return rc == ERROR_PATH_NOT_FOUND || rc == ERROR_FILE_NOT_FOUND ? Health::Missing
                                                                            : Health::Unverified;
        }
        if (a & (FILE_ATTRIBUTE_OFFLINE | FILE_ATTRIBUTE_REPARSE_POINT))
            return Health::Unverified;
    }
    auto a = GetFileAttributesW(path.c_str());
    if (a != INVALID_FILE_ATTRIBUTES)
        return a & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_OFFLINE)
                   ? Health::Unverified
                   : Health::Present;
    DWORD rc = GetLastError();
    return rc == ERROR_PATH_NOT_FOUND || rc == ERROR_FILE_NOT_FOUND ? Health::Missing : Health::Unverified;
}
inline Str healthLabel(Health status) {
    if (status == Health::Missing)
        return tr(L"目标缺失", L"Missing");
    if (status == Health::Present)
        return tr(L"文件存在", L"Found");
    return tr(L"无法核实", L"Unverified");
}
inline Str purpose(const Entry& e) {
    auto rule = classify(e);
    Str name = normalized(rule.title.empty() ? e.name : rule.title);
    if (e.protectedItem())
        return tr(L"Windows 核心或安全组件，已设为只读。",
                  L"Protected Windows or security component. Read-only.");
    if (name == L"onedrive")
        return tr(L"在后台同步 OneDrive 文件。关闭后需手动打开才会同步。",
                  L"Syncs OneDrive files. Start OneDrive manually to sync if disabled.");
    if (name == L"steam")
        return tr(L"预先登录游戏客户端并检查更新，关闭后仍可手动启动。",
                  L"Starts the game client and checks for updates. Can be opened manually.");
    if (name == L"discord" || name == L"微信" || name == L"wechat" || name == L"qq")
        return tr(L"接收消息、语音或来电提醒。关闭后需手动打开应用。",
                  L"Receives messages and calls. Open manually to get notifications if disabled.");
    if (name == L"google chrome" || name == L"microsoft edge")
        return tr(L"可能为浏览器预加载或后台扩展服务，关闭可能延后通知。",
                  L"May preload the browser or keep extensions and notifications active.");
    if (name == L"spotify")
        return tr(L"登录后打开音乐客户端。关闭不影响手动播放。",
                  L"Opens the music player at sign-in. You can still play music manually.");
    if (name == L"startuptray" || lower(base(appPath(e))) == L"startuptray.exe")
        return tr(L"显示托盘图标并处理提醒与延迟计划。", L"Provides the tray, alerts and delayed startup.");
    switch (rule.group) {
    case Office:
        return tr(L"可能预载办公组件或提供快速打开文档的入口。",
                  L"May preload office tools or provide quick access to documents.");
    case Social:
        return tr(L"用于接收消息或会议提醒，关闭后可能延迟通知。",
                  L"May handle messages or meeting alerts. Notifications may be delayed.");
    case Assistant:
        return tr(L"可能提供全局唤起或快捷问答功能。",
                  L"May provide a global shortcut or quick access to an assistant.");
    case Cloud:
        return tr(L"通常负责文件同步或备份。关闭可能暂停同步。",
                  L"Usually handles synchronization or backup. Disabling may pause sync.");
    case Browser:
        return tr(L"可能用于浏览器预加载、更新或扩展通知。",
                  L"May preload the browser or handle updates and extension alerts.");
    case Play:
        return tr(L"可能负责游戏更新、登录或加速。", L"May handle game updates, sign-in or acceleration.");
    case Media:
        return tr(L"可能用于播放控制和媒体快捷键。", L"May provide media controls and playback shortcuts.");
    case Utility:
        return tr(L"可能提供后台工具、常驻菜单或快捷键。",
                  L"May provide a background tool, tray icon or shortcut.");
    case Security:
        return tr(L"可能与安全防护有关，不纳入场景和延迟计划。",
                  L"May protect the device. Excluded from profiles and delays.");
    case System:
        return tr(L"可能与设备或驱动有关，不纳入场景和延迟计划。",
                  L"May support devices or drivers. Excluded from profiles and delays.");
    default:
        return tr(L"暂时无法判断用途，请核对程序路径与厂商。",
                  L"Purpose unknown. Check the path and publisher.");
    }
}
inline int localDay(const FILETIME& ft) {
    FILETIME local{}, midnight{};
    SYSTEMTIME day{};
    if (!FileTimeToLocalFileTime(&ft, &local) || !FileTimeToSystemTime(&local, &day))
        return 0;
    day.wHour = day.wMinute = day.wSecond = day.wMilliseconds = 0;
    if (!SystemTimeToFileTime(&day, &midnight))
        return 0;
    ULARGE_INTEGER t{};
    t.LowPart = midnight.dwLowDateTime;
    t.HighPart = midnight.dwHighDateTime;
    return int(t.QuadPart / 864000000000ULL);
}
struct DayCount {
    int on = 0, off = 0;
    int count() const { return on + off; }
};
struct Trend {
    DayCount total;
    std::array<DayCount, 30> points{};
    int peak = 1, days = 7, today = 0;
    void count(const vector<Record>& records, int period) {
        FILETIME ft{};
        GetSystemTimeAsFileTime(&ft);
        today = localDay(ft);
        days = period == 30 ? 30 : 7;
        total = {};
        points = {};
        peak = 1;
        for (const auto& r : records) {
            if (r.pending)
                continue;
            int i = days - 1 - (today - localDay(r.time));
            if (i < 0 || i >= days)
                continue;
            if (r.kind == ChangeKind::Removed || !r.after.enabled()) {
                ++total.off;
                ++points[i].off;
            } else {
                ++total.on;
                ++points[i].on;
            }
            peak = std::max(peak, points[i].count());
        }
    }
    Str date(int index) const {
        ULARGE_INTEGER u{};
        u.QuadPart = ULONGLONG(today - days + 1 + index) * 864000000000ULL;
        FILETIME f{u.LowPart, u.HighPart};
        SYSTEMTIME t{};
        FileTimeToSystemTime(&f, &t);
        return to_wstring(t.wMonth) + L"/" + to_wstring(t.wDay);
    }
};
inline Str digestName(const Digest& value) {
    Str result;
    for (auto b : value) {
        result += L"0123456789abcdef"[b >> 4];
        result += L"0123456789abcdef"[b & 15];
    }
    return result;
}
inline Str profileName(int k) {
    return k == 0   ? tr(L"办公", L"Work")
           : k == 1 ? tr(L"游戏", L"Gaming")
           : k == 2 ? tr(L"精简", L"Minimal")
                    : tr(L"自定义", L"Custom");
}
inline bool profileAllowed(const Entry& e, Health health) {
    if (!e.writable() || all(e.src) || health != Health::Present)
        return false;
    auto type = classify(e).group;
    if (type == System || type == Security || type == Unsorted)
        return false;
    Str path = lower(appPath(e));
    if (extension(path) != L".exe" || path == lower(exePath()) || base(path).find(L"startuptray") == 0)
        return false;
    for (auto name :
         {L"cmd.exe", L"powershell.exe", L"pwsh.exe", L"rundll32.exe", L"mshta.exe", L"wscript.exe",
          L"cscript.exe", L"python.exe", L"pythonw.exe", L"regsvr32.exe", L"explorer.exe"})
        if (base(path) == name)
            return false;
    return true;
}
inline int recommendation(const Entry& e, int mode) {
    const auto rule = classify(e);
    // Never wake an app the user previously disabled without an explicit choice.
    if (mode == 2)
        return 0;
    if (mode == 0 && (rule.group == Play || rule.group == Media))
        return 0;
    if (mode == 1 && (rule.group == Office || rule.group == Assistant || rule.group == Browser))
        return 0;
    return -1;
}
struct Decision {
    Entry item;
    Digest signature{};
    int choice = -1;
    Health health = Health::Unverified;
    bool eligible = false, exact = false;
    Approval desired;
    bool changes() const { return eligible && choice >= 0 && item.state.enabled() != bool(choice); }
};
inline bool writeSnapshot(HistoryStore& store, const vector<Record>& records, bool demo) {
    if (records.size() > 100 || store.failed)
        return false;
    if (!demo)
        return store.persist(records);
    store.records = records;
    return true;
}
inline Record originalOf(const Decision& d) {
    Record r;
    r.src = d.item.src;
    r.name = d.item.name;
    r.title = friendlyName(d.item).substr(0, 240);
    r.before = d.item.state;
    r.after = d.exact ? d.desired : r.before.flip();
    r.signature = d.signature;
    GetSystemTimeAsFileTime(&r.time);
    return r;
}
struct Profiles {
    int mode = 0;
    int rolledBack = 0;
#ifdef STARTUPTRAY_TEST
    int failAt = -1;
#endif
    bool failed = false;
    SavedNames choices;
    HistoryStore snapshot;
    vector<Decision> plan;
    int changes = 0;
    void start(const Str& dir) {
        choices.path = dir + L"\\profiles-v1.dat";
        failed = !choices.load();
        snapshot.start(dir + L"\\last-profile-v1.dat");
    }
    Str prefix(const Decision& d) const { return to_wstring(mode) + L"|" + digestName(d.signature) + L"|"; }
    bool pick(int index, int value, bool demo) {
        if (failed || index < 0 || index >= int(plan.size()) || !plan[index].eligible || value < -1 ||
            value > 1)
            return false;
        auto& d = plan[index];
        auto next = choices.ids;
        auto key = prefix(d);
        next.erase(std::remove_if(next.begin(), next.end(), [&](auto& v) { return v.rfind(key, 0) == 0; }),
                   next.end());
        if (value != recommendation(d.item, mode))
            next.push_back(key + to_wstring(value + 1));
        if (!demo && (!choices.unchanged() || !choices.save(next)))
            return false;
        choices.ids = next;
        changes -= d.changes();
        d.choice = value;
        changes += d.changes();
        return true;
    }
    void refresh(const Model& m, const std::set<Str>& delayed) {
        plan.clear();
        changes = 0;
        std::set<Str> known(choices.ids.begin(), choices.ids.end());
        for (const auto& e : m.db.entries) {
            Decision d;
            d.item = e;
            d.health = healthOf(e, m.demo);
            d.eligible = !delayed.count(e.id()) && profileAllowed(e, d.health) && fingerprint(e, d.signature);
            if (d.eligible) {
                d.choice = recommendation(e, mode);
                for (int v = 0; v <= 2; v++)
                    if (known.count(prefix(d) + to_wstring(v)))
                        d.choice = v - 1;
                changes += d.changes();
            }
            plan.push_back(std::move(d));
        }
    }
    DWORD run(HWND owner, Model& m, int& done) {
        rolledBack = done = 0;
        if (failed || m.journal.failed || snapshot.failed || !changes || changes > 100)
            return ERROR_NOT_SUPPORTED;
        Inventory fresh;
        const Inventory* inventory = &m.db;
        if (!m.demo) {
            std::set<Source> sources;
            std::set<Str> ids;
            for (const auto& d : plan)
                if (d.changes()) {
                    sources.insert(d.item.src);
                    ids.insert(d.item.id());
                }
            for (auto source : sources)
                scanSource(fresh, source);
            if (!fresh.issues.empty())
                return ERROR_READ_FAULT;
            m.identityCache.populate(fresh, &ids);
            inventory = &fresh;
        }
        vector<Record> batch;
        std::set<Str> selected;
        for (auto& d : plan)
            if (d.changes()) {
                const auto* item = inventory->find(d.item.id());
                Digest current{};
                if (!selected.insert(d.item.id()).second || !item || !item->sameSource(d.item) ||
                    !(item->state == d.item.state) || !profileAllowed(*item, healthOf(*item, m.demo)) ||
                    !fingerprint(*item, current) || current != d.signature)
                    return ERROR_REVISION_MISMATCH;
                batch.push_back(originalOf(d));
            }
        if (batch.empty() || int(batch.size()) != changes)
            return ERROR_REVISION_MISMATCH;
        auto previous = snapshot.records;
        if (!writeSnapshot(snapshot, batch, m.demo))
            return backupFailed;
        for (auto& r : batch) {
            Entry e = *inventory->find(r.id());
            DWORD rc = 0;
#ifdef STARTUPTRAY_TEST
            if (m.demo && failAt == done)
                rc = ERROR_CANCELLED;
            else
#endif
                rc = m.apply(owner, e, r.after, ChangeKind::Switch, &r.signature);
            if (rc) {
                // Only reverse changes that can still be proven to match this batch.
                bool ambiguous = rc == ERROR_WRITE_FAULT || rc == historyIncomplete;
                int committed = done + int(ambiguous);
                vector<Record> keep;
                for (int k = committed - 1; k >= 0; k--) {
                    auto& record = batch[k];
                    if (m.journal.failed || (k == done && ambiguous)) {
                        keep.push_back(record);
                        continue;
                    }
                    Inventory verify;
                    if (m.demo)
                        verify = m.db;
                    else {
                        scanSource(verify, record.src);
                        m.identityCache.populate(verify);
                    }
                    auto current = verify.find(record.id());
                    if (!current || !verify.issues.empty() || record.status(verify) != Recovery::Ready ||
                        !profileAllowed(*current, healthOf(*current, m.demo)) ||
                        m.apply(owner, *current, record.before, ChangeKind::Undo, &record.signature)) {
                        keep.push_back(record);
                    } else
                        ++rolledBack;
                }
                done -= rolledBack;
                std::reverse(keep.begin(), keep.end());
                if (!writeSnapshot(snapshot, keep.empty() ? previous : keep, m.demo))
                    return backupFailed;
                return rc;
            }
            ++done;
        }
        return 0;
    }
    DWORD undo(HWND owner, Model& m, int& done, int& skipped) {
        done = skipped = 0;
        if (snapshot.failed || m.journal.failed)
            return backupFailed;
        for (auto& r : snapshot.records) {
            auto state = r.status(m.db);
            auto e = m.db.find(r.id());
            if (state == Recovery::Already)
                continue;
            if (!e || state != Recovery::Ready || !profileAllowed(*e, healthOf(*e, m.demo))) {
                ++skipped;
                continue;
            }
            auto rc = m.apply(owner, *e, r.before, ChangeKind::Undo, &r.signature);
            if (rc)
                return rc;
            ++done;
        }
        if (!skipped && !writeSnapshot(snapshot, {}, m.demo))
            return backupFailed;
        return 0;
    }
};
} // namespace st
