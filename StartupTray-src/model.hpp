#pragma once
#include "safety.hpp"

namespace st {
// Pins contain source-qualified names only. Use a length-prefixed file, not delimited commands.
struct SavedNames {
    vector<Str> ids;
    Str path;
    bool configured = false;
    void start(const Str& filename = L"pins.dat") {
        auto base = known(FOLDERID_LocalAppData);
        if (!base.empty())
            path = base + L"\\StartupTray\\" + filename;
    }
    bool load() {
        if (path.empty())
            return false;
        HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr,
                               OPEN_EXISTING, 0, nullptr);
        if (f == INVALID_HANDLE_VALUE) {
            auto ec = GetLastError();
            return ec == ERROR_FILE_NOT_FOUND || ec == ERROR_PATH_NOT_FOUND;
        }
        auto read = [&](void* buf, DWORD sz) {
            DWORD n;
            return ReadFile(f, buf, sz, &n, nullptr) && n == sz;
        };
        vector<Str> tmp;
        DWORD magic = 0, count = 0;
        bool ok = read(&magic, 4) && magic == 0x31505453 && read(&count, 4) && count <= 1024 &&
                  GetFileSize(f, nullptr) < 4194304;
        for (DWORD i = 0; i < count && ok; i++) {
            DWORD len = 0;
            ok = read(&len, 4) && len > 2 && len < 32768;
            if (ok) {
                Str id(len, 0);
                ok = read(id.data(), len * 2) && id[1] == L'|';
                tmp.push_back(id);
            }
        }
        ok = ok && SetFilePointer(f, 0, nullptr, FILE_CURRENT) == GetFileSize(f, nullptr);
        CloseHandle(f);
        if (ok) {
            ids.swap(tmp);
            configured = true;
        }
        return ok;
    }
    bool unchanged() const {
        SavedNames current;
        current.path = path;
        return current.load() && current.configured == configured && current.ids == ids;
    }
    bool save(const vector<Str>& next) {
        if (path.empty() || next.size() > 1024)
            return false;
        const Str dir = path.substr(0, path.find_last_of(L'\\'));
        if (!CreateDirectoryW(dir.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
            return false;
        Str tmp =
            path + L"." + to_wstring(GetCurrentProcessId()) + L"." + to_wstring(GetTickCount64()) + L".tmp";
        HANDLE f =
            CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (f == INVALID_HANDLE_VALUE)
            return false;
        auto write = [&](const void* buf, DWORD sz) {
            DWORD n;
            return WriteFile(f, buf, sz, &n, nullptr) && n == sz;
        };
        DWORD magic = 0x31505453, count = DWORD(next.size());
        bool ok = write(&magic, 4) && write(&count, 4);
        for (const auto& id : next) {
            DWORD len = DWORD(id.size());
            if (!(ok = ok && len > 2 && len < 32768 && write(&len, 4) && write(id.data(), len * 2)))
                break;
        }
        ok = ok && FlushFileBuffers(f);
        CloseHandle(f);
        if (!ok ||
            !MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            DeleteFileW(tmp.c_str());
            return false;
        }
        configured = true;
        ids = next;
        return true;
    }
};
struct Pins : SavedNames {
    bool has(const Entry& e) const { return std::find(ids.begin(), ids.end(), e.id()) != ids.end(); }
    void initial(const Inventory& db) {
        if (configured)
            return;
        ids.clear();
        for (const auto& e : db.entries)
            if (e.writable() && ids.size() < 4)
                ids.push_back(e.id());
    }
};
struct Event {
    enum Kind { Switch, Pin, Add, Assignment } type = Switch;
    Entry before;
    Approval after;
    vector<Str> previous;
    Digest signature{};
};
struct Model {
    Pins pins;
    SavedNames assignments;
    Inventory db;
    IdentityCache identityCache;
    HistoryStore journal;
    vector<Event> history;
    bool demo = false;
    bool sampleSession = false;
    bool pinError = false;
    bool categoryError = false;
    static Str groupPrefix(int k) { return Str(1, categoryCodes[k]) + L"|"; }
    static Str labelPrefix(int k) { return L"n|" + groupPrefix(k); }
    Str labelFor(int k) const {
        if (k < 0 || k >= CategoryCount)
            return tr(L"全部应用", L"All apps");
        auto prefix = labelPrefix(k);
        for (const auto& s : assignments.ids)
            if (s.rfind(prefix, 0) == 0 && s.size() > 4)
                return clean(s.substr(4, 16));
        return k < BuiltinCount ? groupLabel(k) : L"";
    }
    bool validGroup(int k) const {
        return k >= 0 && k < CategoryCount && (k < BuiltinCount || !labelFor(k).empty());
    }
    int availableGroup() const {
        for (int k = BuiltinCount; k < CategoryCount; k++)
            if (!validGroup(k))
                return k;
        return -1;
    }
    int manual(const Entry& entry) const {
        const auto id = entry.id();
        for (const auto& key : assignments.ids) {
            if (key.size() <= 2 || key.compare(2, Str::npos, id) != 0)
                continue;
            auto k = decodeGroup(key[0]);
            if (validGroup(k))
                return k;
        }
        return -1;
    }
    int group(const Entry& entry) const {
        int picked = manual(entry);
        return picked >= 0 ? picked : int(classify(entry).group);
    }
    bool saveGroups(const vector<Str>& next) {
        if (demo) {
            assignments.ids = next;
            return true;
        }
        return !categoryError && assignments.save(next);
    }
    static bool isAssignment(const Str& value, const Str& id) {
        return value.size() > 2 && decodeGroup(value[0]) >= 0 && value.compare(2, Str::npos, id) == 0;
    }
    DWORD commitGroups(const vector<Str>& next) {
        if (assignments.ids == next)
            return 0;
        Event ev;
        ev.type = Event::Assignment;
        ev.previous = assignments.ids;
        if (!saveGroups(next))
            return ERROR_WRITE_FAULT;
        remember(ev);
        return 0;
    }
    DWORD nameGroup(int k, Str name, const Entry* move = nullptr) {
        if (k < 0 || k >= CategoryCount)
            return ERROR_INVALID_PARAMETER;
        name = clean(name);
        if (name.empty() || name.size() > 16 || name == L"全部应用" || name == L"常用应用" ||
            lower(name) == L"all apps" || lower(name) == L"pinned")
            return ERROR_INVALID_NAME;
        for (int i = 0; i < CategoryCount; ++i)
            if (i != k && (lower(name) == lower(labelFor(i)) ||
                           (i < BuiltinCount && (lower(name) == lower(groupLabel(i, true)) ||
                                                 lower(name) == lower(groupLabel(i, false))))))
                return ERROR_ALREADY_EXISTS;
        const Str prefix = labelPrefix(k);
        const auto id = move ? move->id() : L"";
        vector<Str> next;
        for (auto& line : assignments.ids) {
            if (line.rfind(prefix, 0) == 0 || (move && isAssignment(line, id)))
                continue;
            next.push_back(line);
        }
        if (k >= BuiltinCount || name != groupLabel(k))
            next.push_back(prefix + name);
        if (move)
            next.push_back(groupPrefix(k) + id);
        return commitGroups(next);
    }
    DWORD deleteGroup(int k) {
        if (k < BuiltinCount || !validGroup(k))
            return ERROR_INVALID_PARAMETER;
        vector<Str> next;
        auto title = labelPrefix(k), assignment = groupPrefix(k);
        for (auto& line : assignments.ids)
            if (line.rfind(title, 0) != 0 && line.rfind(assignment, 0) != 0)
                next.push_back(line);
        return commitGroups(next);
    }
    DWORD assign(const Entry& entry, int picked) {
        if (picked != -1 && !validGroup(picked))
            return ERROR_INVALID_PARAMETER;
        if (manual(entry) == picked)
            return 0;
        auto next = assignments.ids;
        auto id = entry.id();
        next.erase(
            std::remove_if(next.begin(), next.end(), [&](const Str& line) { return isAssignment(line, id); }),
            next.end());
        if (picked >= 0)
            next.push_back(groupPrefix(picked) + id);
        return commitGroups(next);
    }
    // Stable single-character records carry category overrides. o|source|name records carry ordering only.
    // Commit a move and its position together, with a single undo snapshot.
    using Groups = std::array<vector<int>, CategoryCount>;
    Groups grouped() const {
        Groups groups;
        std::map<Str, size_t> ranks;
        for (size_t k = 0; k < assignments.ids.size(); k++) {
            auto& key = assignments.ids[k];
            if (key.rfind(L"o|", 0) == 0)
                ranks.emplace(key.substr(2), k);
        }
        vector<size_t> order(db.entries.size(), assignments.ids.size());
        for (int i = 0; i < int(db.entries.size()); ++i) {
            const Entry& e = db.entries[i];
            groups[group(e)].push_back(i);
            auto it = ranks.find(e.id());
            if (it != ranks.end())
                order[i] = it->second;
        }
        for (auto& list : groups)
            std::stable_sort(list.begin(), list.end(), [&](int a, int b) { return order[a] < order[b]; });
        return groups;
    }
    DWORD arrange(int index, int destination, int position) {
        if (index < 0 || index >= int(db.entries.size()) || !validGroup(destination) || position < 0)
            return ERROR_INVALID_PARAMETER;
        const Entry& e = db.entries[index];
        auto lists = grouped();
        auto& list = lists[destination];
        auto old = list;
        list.erase(std::remove(list.begin(), list.end(), index), list.end());
        list.insert(list.begin() + std::min(position, int(list.size())), index);
        if (old == list)
            return 0;
        std::set<Str> replaced;
        for (int i : list)
            replaced.insert(L"o|" + db.entries[i].id());
        vector<Str> next;
        const auto id = e.id();
        const bool change = group(e) != destination;
        for (auto& key : assignments.ids) {
            if (replaced.count(key))
                continue;
            if (change && isAssignment(key, id))
                continue;
            next.push_back(key);
        }
        if (change)
            next.push_back(groupPrefix(destination) + id);
        for (int i : list)
            next.push_back(L"o|" + db.entries[i].id());
        return commitGroups(next);
    }
    DWORD placePin(int index, int position) {
        if (index < 0 || index >= int(db.entries.size()) || position < 0)
            return ERROR_INVALID_PARAMETER;
        const auto id = db.entries[index].id();
        auto list = pins.ids;
        list.erase(std::remove(list.begin(), list.end(), id), list.end());
        auto it = list.begin();
        // Missing or temporarily unreadable entries still keep their saved positions.
        while (it != list.end() && position > 0) {
            if (db.find(*it))
                --position;
            ++it;
        }
        list.insert(it, id);
        if (list == pins.ids)
            return 0;
        Event ev;
        ev.type = Event::Pin;
        ev.previous = pins.ids;
        if (pinError || !savePins(list))
            return ERROR_WRITE_FAULT;
        remember(ev);
        return 0;
    }
    enum Filter { All, On, Off, Pinned } filter = All;
    vector<int> visible(bool full, Str query = L"", int category = -1) const {
        vector<int> rows;
        if (!full) {
            if (pins.ids.empty())
                return rows;
            std::map<Str, int> byId;
            for (size_t i = 0; i < db.entries.size(); ++i)
                byId.emplace(db.entries[i].id(), int(i));
            for (const auto& id : pins.ids) {
                auto it = byId.find(id);
                if (it != byId.end())
                    rows.push_back(it->second);
            }
        } else {
            query = lower(trim(query));
            for (int i = 0; i < int(db.entries.size()); ++i) {
                const auto& e = db.entries[i];
                if (category >= 0 && group(e) != category)
                    continue;
                if (filter == On && !e.state.enabled())
                    continue;
                if (filter == Off && (!e.state.known() || e.state.enabled()))
                    continue;
                if (filter == Pinned && !pins.has(e))
                    continue;
                if (!query.empty() &&
                    lower(e.display + L" " + e.name + L" " + e.cmd + L" " + label(e.src) + L" " +
                          cardSource(e.src) + L" " + friendlyName(e) + L" " + labelFor(group(e)) + L" " +
                          e.identity.product + L" " + e.identity.vendor + L" " + e.identity.description +
                          L" " + e.identity.target)
                            .find(query) == Str::npos)
                    continue;
                rows.push_back(i);
            }
            // The grid and the compact panel use the same saved pin order.
            std::map<Str, size_t> rank;
            for (size_t i = 0; i < pins.ids.size(); ++i)
                rank.emplace(pins.ids[i], i);
            vector<size_t> priority(db.entries.size(), pins.ids.size());
            for (int i : rows) {
                auto found = rank.find(db.entries[i].id());
                if (found != rank.end())
                    priority[i] = found->second;
            }
            std::stable_sort(rows.begin(), rows.end(),
                             [&](int a, int b) { return priority[a] < priority[b]; });
        }
        return rows;
    }
    void loadPinDetails() {
        std::set<Str> wanted(pins.ids.begin(), pins.ids.end());
        identityCache.populate(db, &wanted, true);
    }
    void reload(bool justPins = false, bool light = false) {
        if (!demo) {
            db = scan();
            if (justPins) {
                pins.initial(db);
                if (!light)
                    loadPinDetails();
            } else
                identityCache.populate(db);
        }
        pins.initial(db);
    }
    void remember(const Event& ev) {
        if (history.size() >= 40)
            history.erase(history.begin());
        history.push_back(ev);
    }
    bool savePins(const vector<Str>& next) {
        if (demo) {
            pins.ids = next;
            pins.configured = true;
            return true;
        }
        return !pinError && pins.save(next);
    }
    DWORD pin(const Entry& e) {
        auto list = pins.ids;
        if (pins.has(e))
            list.erase(std::remove(list.begin(), list.end(), e.id()), list.end());
        else
            list.push_back(e.id());
        Event ev;
        ev.type = Event::Pin;
        ev.previous = pins.ids;
        ev.before = e;
        if (!savePins(list))
            return ERROR_WRITE_FAULT;
        pinError = false;
        remember(ev);
        return 0;
    }
    DWORD apply(HWND owner, const Entry& before, const Approval& after,
                ChangeKind action = ChangeKind::Switch, const Digest* expected = nullptr) {
        if (!demo) {
            if (!before.writable() || !transition(before.state, after))
                return ERROR_NOT_SUPPORTED;
            if (!confirmSwitch(owner, before, after, action))
                return ERROR_CANCELLED;
            if (auto rc = journal.begin(action, before, after, friendlyName(before)))
                return rc;
            if (expected && *expected != journal.records.back().signature)
                return journal.finish(ERROR_REVISION_MISMATCH);
            return journal.finish(change(owner, before, after));
        }
        auto rc = validChange(db.find(before.id()), before, after);
        if (rc)
            return rc;
        for (auto& e : db.entries)
            if (e.id() == before.id()) {
                if (sampleSession) {
                    Record r;
                    r.kind = action;
                    r.src = e.src;
                    r.name = e.name;
                    r.title = friendlyName(e);
                    r.before = e.state;
                    r.after = after;
                    GetSystemTimeAsFileTime(&r.time);
                    if (fingerprint(e, r.signature)) {
                        if (journal.records.size() >= HistoryStore::limit)
                            journal.records.erase(journal.records.begin());
                        journal.records.push_back(r);
                    }
                }
                e.state = after;
                return 0;
            }
        return ERROR_NOT_FOUND;
    }
    DWORD toggle(HWND owner, Entry before) {
        const auto dest = before.state.flip();
        if (auto ec = validChange(db.find(before.id()), before, dest))
            return ec;
        if (DWORD ec = apply(owner, before, dest))
            return ec;
        Event event{Event::Switch, before, dest};
        if (!demo)
            event.signature = journal.records.back().signature;
        remember(event);
        return 0;
    }
    DWORD restore(HWND owner, int index) {
        if (index < 0 || index >= int(journal.records.size()))
            return ERROR_INVALID_PARAMETER;
        if (journal.failed)
            return backupFailed;
        const Record saved = journal.records[index];
        Inventory fresh;
        if (demo)
            fresh = db;
        else {
            scanSource(fresh, saved.src);
            if (!fresh.issues.empty())
                return ERROR_READ_FAULT;
            identityCache.populate(fresh);
        }
        if (saved.status(fresh) != Recovery::Ready)
            return ERROR_REVISION_MISMATCH;
        Entry now = *fresh.find(saved.id());
        if (saved.shortcut()) {
            if (demo)
                return ERROR_NOT_SUPPORTED;
            auto rc = removeCreatedLink(owner, journal, now, saved.signature);
            if (!rc)
                history.erase(std::remove_if(history.begin(), history.end(),
                                             [&](const Event& ev) {
                                                 return ev.type == Event::Add &&
                                                        ev.before.id() == saved.id() &&
                                                        ev.signature == saved.signature;
                                             }),
                              history.end());
            return rc;
        }
        if (auto rc = validChange(&now, now, saved.before))
            return rc;
        if (auto rc = apply(owner, now, saved.before, ChangeKind::Restore, &saved.signature))
            return rc;
        Event ev{Event::Switch, now, saved.before};
        ev.signature = saved.signature;
        remember(ev);
        return 0;
    }
    DWORD undo(HWND owner) {
        if (history.empty())
            return ERROR_NO_MORE_ITEMS;
        const auto ev = history.back();
        DWORD ec = 0;
        if (ev.type == Event::Assignment) {
            if (!saveGroups(ev.previous))
                return ERROR_WRITE_FAULT;
        } else if (ev.type == Event::Pin) {
            if (!savePins(ev.previous))
                return ERROR_WRITE_FAULT;
        } else if (ev.type == Event::Switch) {
            Entry now = ev.before;
            now.state = ev.after;
            ec = apply(owner, now, ev.before.state, ChangeKind::Undo, &ev.signature);
        } else {
            ec = demo ? ERROR_NOT_SUPPORTED : removeCreatedLink(owner, journal, ev.before, ev.signature);
        }
        if (!ec || ec == ERROR_REVISION_MISMATCH)
            history.pop_back();
        return ec;
    }
    // A user-selected local executable only. A shortcut is created after a visible confirmation.
    DWORD addShortcut(HWND owner, Str path) {
#ifdef STARTUPTRAY_TEST
        if (!testRoot || testFolder.empty() || known(FOLDERID_Startup) != testFolder)
            return ERROR_ACCESS_DENIED;
#endif
        if (demo || !local(path) || extension(path) != L".exe")
            return ERROR_BAD_PATHNAME;
        DWORD attrs = GetFileAttributesW(path.c_str());
        if (attrs == INVALID_FILE_ATTRIBUTES ||
            (attrs & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)))
            return ERROR_FILE_NOT_FOUND;
        Entry target{Personal, stem(path), path};
        target.identity.target = path;
        if (target.protectedItem())
            return ERROR_NOT_SUPPORTED;
        const Str dir = known(FOLDERID_Startup), name = stem(path) + L".lnk";
        if (dir.empty() || !local(dir) || dir.size() + name.size() + 2 >= MAX_PATH)
            return ERROR_BAD_PATHNAME;
        Str dest = dir + L"\\" + name;
        for (const auto& e : db.entries) {
            const auto existing = folder(e.src) ? shortcutTarget(e.cmd) : executable(e.cmd);
            if (!existing.empty() && !_wcsicmp(existing.c_str(), path.c_str()))
                return ERROR_ALREADY_EXISTS;
        }
        if (GetFileAttributesW(dest.c_str()) != INVALID_FILE_ATTRIBUTES ||
            getApproval(Personal, name).kind != Approval::Kind::Absent)
            return ERROR_ALREADY_EXISTS;
#ifndef STARTUPTRAY_TEST
        Str msg =
            tr(L"在个人启动文件夹中新建快捷方式？\n\n", L"Create a shortcut in your Startup folder?\n\n") +
            clean(path) +
            tr(L"\n\n下次登录时 Windows 将启动此程序。",
               L"\n\nWindows will launch this app at your next sign-in.");
        if (MessageBoxW(owner, msg.c_str(), tr(L"添加启动项", L"Add startup app"),
                        MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) != IDYES)
            return ERROR_CANCELLED;
#else
        (void)owner;
#endif
        if (!CreateDirectoryW(dir.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
            return GetLastError();
        IShellLinkW* link = nullptr;
        IPersistFile* file = nullptr;
        if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&link))))
            return ERROR_OPEN_FAILED;
        HRESULT hr = link->SetPath(path.c_str());
        if (SUCCEEDED(hr))
            hr = link->SetWorkingDirectory(path.substr(0, path.find_last_of(L'\\')).c_str());
        if (SUCCEEDED(hr) && !_wcsicmp(path.c_str(), exePath().c_str()))
            hr = link->SetArguments(L"--tray");
        if (SUCCEEDED(hr))
            hr = link->QueryInterface(IID_PPV_ARGS(&file));
        Str tmp = dir + L"\\StartupTray-" + to_wstring(GetCurrentProcessId()) + L"-" +
                  to_wstring(GetTickCount64()) + L".tmp";
        if (SUCCEEDED(hr) && GetFileAttributesW(tmp.c_str()) != INVALID_FILE_ATTRIBUTES)
            hr = E_FAIL;
        if (SUCCEEDED(hr))
            hr = file->Save(tmp.c_str(), TRUE);
        if (file)
            file->Release();
        link->Release();
        if (FAILED(hr))
            return ERROR_WRITE_FAULT;
        Entry e{Personal, name, dest, stem(name), fileStamp(tmp), {}};
        if (e.stamp.empty() || getApproval(Personal, name).kind != Approval::Kind::Absent) {
            DeleteFileW(tmp.c_str());
            return ERROR_REVISION_MISMATCH;
        }
        if (auto rc = journal.begin(ChangeKind::Created, e, {}, e.display, tmp)) {
            DeleteFileW(tmp.c_str());
            return rc;
        }
        if (!MoveFileExW(tmp.c_str(), dest.c_str(), MOVEFILE_WRITE_THROUGH)) {
            DWORD rc = GetLastError();
            DeleteFileW(tmp.c_str());
            return journal.finish(rc);
        }
        e.stamp = fileStamp(dest);
        Digest installed{};
        if (e.stamp.empty() || !fingerprint(e, installed) || installed != journal.records.back().signature ||
            !(getApproval(Personal, name) == e.state))
            return journal.finish(ERROR_WRITE_FAULT);
        if (auto rc = journal.finish(0))
            return rc;
        Event ev{Event::Add, e};
        ev.signature = journal.records.back().signature;
        remember(ev);
        return 0;
    }
};
inline Str explain(DWORD ec) {
    switch (ec) {
    case backupFailed:
        return tr(L"无法保存或验证本地备份，已停止修改。请检查存储空间与历史文件。",
                  L"Unable to save or verify a backup. No change was made. Check disk space and your history "
                  L"file.");
    case historyIncomplete:
        return tr(L"操作结果未能写入历史，已保留修改前的备份。请刷新核对当前状态。",
                  L"Unable to save the result. The previous state is backed up. Refresh to verify the "
                  L"current state.");
    case ERROR_READ_FAULT:
        return tr(L"启动来源读取不完整，已停止修改。请刷新后再试。",
                  L"Startup source could not be fully read. Refresh and try again.");
    case ERROR_REVISION_MISMATCH:
        return tr(L"启动项已发生变化，已停止写入。请刷新后检查。",
                  L"The startup item has changed. No change was made. Refresh and review it.");
    case ERROR_CANCELLED:
        return tr(L"已取消，没有更改", L"Canceled. No changes made.");
    case ERROR_BAD_PATHNAME:
        return tr(L"请选择本地磁盘上的 .exe 应用程序。", L"Select an .exe on a local drive.");
    case ERROR_ALREADY_EXISTS:
    case ERROR_FILE_EXISTS:
        return tr(L"已存在相同应用或同名启动记录，请在列表或系统设置中检查。",
                  L"This app or name already exists. Check the list or Windows Settings.");
    case ERROR_NOT_SUPPORTED:
        return tr(L"此项目只读，请在 Windows 启动设置中检查。",
                  L"This item is read-only. Check Windows startup settings.");
    case ERROR_ACCESS_DENIED:
        return tr(L"访问被拒绝，请检查权限或 Windows 启动设置。",
                  L"Access denied. Check permissions or Windows startup settings.");
    case ERROR_WRITE_FAULT:
        return tr(L"未能保存或验证更改，已重新读取状态。",
                  L"Unable to save or verify the change. Status was refreshed.");
    default:
        return tr(L"无法完成操作，错误码 ", L"Operation failed with error ") + to_wstring(ec) +
               tr(L"。", L".");
    }
}
} // namespace st
