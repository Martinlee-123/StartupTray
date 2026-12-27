#pragma once
#include "insights.hpp"
#include <tlhelp32.h>
namespace st {
inline bool validWait(int seconds) {
    return seconds == 30 || seconds == 60 || seconds == 120;
}
inline int waitSeconds(const Record& r) {
    for (int n : {30, 60, 120})
        if (r.title.rfind(to_wstring(n) + L"|", 0) == 0)
            return n;
    return 0;
}
inline bool hasTrayLogin(const Inventory& db) {
    for (const auto& item : db.entries) {
        if (item.src != Personal || !item.state.enabled() || extension(item.cmd) != L".lnk" ||
            !local(item.cmd))
            continue;
        DWORD a = GetFileAttributesW(item.cmd.c_str());
        if (a == INVALID_FILE_ATTRIBUTES || a & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_OFFLINE))
            continue;
        Str args;
        if (lower(shortcutTarget(item.cmd, &args)) == lower(exePath()) && trim(args) == L"--tray")
            return true;
    }
    return false;
}
inline Str delayStamp(const Entry& e, bool demo) {
    if (!profileAllowed(e, healthOf(e, demo)))
        return {};
    if (demo)
        return L"sample";
    const Str path = appPath(e);
    if (!plainDrive(path) || path.size() >= MAX_PATH || path.find(L'"') != Str::npos)
        return {};
    if (e.src == User) {
        auto cmd = trim(e.cmd);
        if (cmd != L"\"" + path + L"\"" && (cmd != path || path.find_first_of(L" \t") != Str::npos))
            return {};
    } else if (e.src == Personal && extension(e.cmd) == L".lnk") {
        Str args;
        if (shortcutTarget(e.cmd, &args) != path || !trim(args).empty())
            return {};
    } else
        return {};
    // Restrict deferral to directly selected GUI applications. Never replay a command line.
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                           FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return {};
    BY_HANDLE_FILE_INFORMATION info{};
    IMAGE_DOS_HEADER dos{};
    DWORD n = 0;
    IMAGE_NT_HEADERS64 nt{};
    bool ok = GetFileInformationByHandle(h, &info) &&
              !(info.dwFileAttributes &
                (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_OFFLINE | FILE_ATTRIBUTE_REPARSE_POINT)) &&
              ReadFile(h, &dos, sizeof(dos), &n, nullptr) && n == sizeof(dos) &&
              dos.e_magic == IMAGE_DOS_SIGNATURE && dos.e_lfanew > 0 && dos.e_lfanew < 1024 * 1024 &&
              SetFilePointer(h, dos.e_lfanew, nullptr, FILE_BEGIN) != INVALID_SET_FILE_POINTER &&
              ReadFile(h, &nt, sizeof(nt), &n, nullptr) && n == sizeof(nt) &&
              nt.Signature == IMAGE_NT_SIGNATURE && !(nt.FileHeader.Characteristics & IMAGE_FILE_DLL) &&
              nt.OptionalHeader.Subsystem == IMAGE_SUBSYSTEM_WINDOWS_GUI;
    CloseHandle(h);
    if (!ok)
        return {};
    return to_wstring(info.dwVolumeSerialNumber) + L"/" + to_wstring(info.nFileIndexHigh) + L"/" +
           to_wstring(info.nFileIndexLow) + L"/" + fileStamp(path);
}
// Refuse an automatic second launch if this session already has the target
// running, or a same-name process cannot be checked.
inline bool clearToStart(const Str& path) {
    DWORD session = 0;
    if (!ProcessIdToSessionId(GetCurrentProcessId(), &session))
        return false;
    HANDLE list = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (list == INVALID_HANDLE_VALUE)
        return false;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    const Str expected = lower(path), name = base(expected);
    bool clear = false;
    if (Process32FirstW(list, &pe)) {
        do {
            if (name != lower(pe.szExeFile))
                continue;
            DWORD otherSession = 0;
            if (!ProcessIdToSessionId(pe.th32ProcessID, &otherSession)) {
                CloseHandle(list);
                return false;
            }
            if (otherSession != session)
                continue;
            HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pe.th32ProcessID);
            wchar_t image[32768];
            DWORD count = 32768;
            bool readable = process && QueryFullProcessImageNameW(process, 0, image, &count);
            if (process)
                CloseHandle(process);
            if (!readable || lower(Str(image, count)) == expected) {
                CloseHandle(list);
                return false;
            }
        } while (Process32NextW(list, &pe));
        clear = GetLastError() == ERROR_NO_MORE_FILES;
    }
    CloseHandle(list);
    return clear;
}
struct Delays {
    HistoryStore storage;
    std::map<Str, ULONGLONG> due;
    const Record* get(const Str& id) const {
        for (auto& r : storage.records)
            if (r.id() == id)
                return &r;
        return nullptr;
    }
    std::set<Str> reserved() const {
        std::set<Str> result;
        for (const auto& r : storage.records)
            result.insert(r.id());
        return result;
    }
    bool matches(const Record& r, const Inventory& db, bool demo) const {
        if (storage.failed || !r.before.enabled() || r.after.enabled() || r.kind != ChangeKind::Switch ||
            !waitSeconds(r) || r.pending || r.status(db) != Recovery::Ready)
            return false;
        const auto* e = db.find(r.id());
        auto stamp = delayStamp(*e, demo);
        return !stamp.empty() && r.title == to_wstring(waitSeconds(r)) + L"|" + stamp;
    }
    DWORD set(HWND owner, Model& m, const Entry& item, int seconds) {
        if (storage.failed || m.journal.failed || !validWait(seconds) || (!m.demo && !hasTrayLogin(m.db)))
            return ERROR_NOT_SUPPORTED;
        auto stamp = delayStamp(item, m.demo);
        if (stamp.empty())
            return ERROR_NOT_SUPPORTED;
        auto records = storage.records;
        const auto* old = get(item.id());
        if (old) {
            if (!matches(*old, m.db, m.demo))
                return ERROR_REVISION_MISMATCH;
            for (auto& r : records)
                if (r.id() == item.id())
                    r.title = to_wstring(seconds) + L"|" + stamp;
            if (!writeSnapshot(storage, records, m.demo))
                return backupFailed;
            if (due.count(item.id()))
                due[item.id()] = GetTickCount64() + seconds * 1000;
            return 0;
        }
        if (!item.state.enabled() || records.size() >= 100)
            return ERROR_NOT_SUPPORTED;
        Decision d;
        d.item = item;
        if (!fingerprint(item, d.signature))
            return ERROR_READ_FAULT;
        auto r = originalOf(d);
        r.title = to_wstring(seconds) + L"|" + stamp;
        records.push_back(r);
        if (!writeSnapshot(storage, records, m.demo))
            return backupFailed;
        auto rc = m.apply(owner, item, r.after, ChangeKind::Switch, &r.signature);
        if (rc && rc != ERROR_WRITE_FAULT && rc != historyIncomplete) {
            records.pop_back();
            if (!writeSnapshot(storage, records, m.demo))
                return backupFailed;
        }
        return rc;
    }
    DWORD cancel(HWND owner, Model& m, const Str& id, bool restore) {
        const auto* rec = get(id);
        if (!rec || storage.failed)
            return ERROR_NOT_FOUND;
        if (restore) {
            if (!matches(*rec, m.db, m.demo))
                return ERROR_REVISION_MISMATCH;
            auto rc = m.apply(owner, *m.db.find(id), rec->before, ChangeKind::Undo, &rec->signature);
            if (rc)
                return rc;
        }
        due.erase(id);
        auto rows = storage.records;
        rows.erase(std::remove_if(rows.begin(), rows.end(), [&](const Record& r) { return r.id() == id; }),
                   rows.end());
        return writeSnapshot(storage, rows, m.demo) ? 0 : backupFailed;
    }
    void arm(ULONGLONG now) {
        due.clear();
        if (storage.failed)
            return;
        for (auto& r : storage.records)
            if (!r.pending && r.kind == ChangeKind::Switch && !all(r.src) && waitSeconds(r))
                due[r.id()] = now + 1000 * waitSeconds(r);
    }
    // One-shot deadlines, never a polling loop. Only an explicit --tray login can arm these.
    static constexpr ULONGLONG graceMs = 30000;
    vector<Str> take(ULONGLONG now, bool* skipped = nullptr) {
        vector<Str> result;
        for (auto it = due.begin(); it != due.end();) {
            if (it->second <= now) {
                // Do not unexpectedly launch an app long after resuming from sleep.
                if (now - it->second <= graceMs)
                    result.push_back(it->first);
                else if (skipped)
                    *skipped = true;
                it = due.erase(it);
            } else
                ++it;
        }
        return result;
    }
#ifndef STARTUPTRAY_TEST
    bool startDue(const Str& id) {
        const auto* r = get(id);
        Bytes disk;
        if (!r || all(r->src) || elevated() || storage.failed || storage.path.empty() ||
            !bytesFromFile(storage.path, disk, HistoryStore::maxFile) || disk != storage.image)
            return false;
        Inventory fresh;
        scanSource(fresh, r->src);
        if (!fresh.issues.empty())
            return false;
        IdentityCache info;
        info.populate(fresh);
        if (!matches(*r, fresh, false))
            return false;
        const auto& e = *fresh.find(id);
        Str path = appPath(e), work = path.substr(0, path.find_last_of(L'\\'));
        if (!clearToStart(path) || !matches(*r, fresh, false))
            return false;
        STARTUPINFOW si{};
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi{};
        if (!CreateProcessW(path.c_str(), nullptr, nullptr, nullptr, FALSE, 0, nullptr, work.c_str(), &si,
                            &pi))
            return false;
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        return true;
    }
#endif
};
} // namespace st
