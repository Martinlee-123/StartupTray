#pragma once
#include "startup.hpp"
#include <wincrypt.h>
#include <dpapi.h>
#include <bcrypt.h>

namespace st {
constexpr DWORD backupFailed = 0xe0010001u;
constexpr DWORD historyIncomplete = 0xe0010002u;
using Bytes = vector<BYTE>;
using Digest = std::array<BYTE, 32>;

inline bool bytesFromFile(const Str& path, Bytes& data, DWORD maxSize, bool absentOK = false,
                          BY_HANDLE_FILE_INFORMATION* metadata = nullptr) {
    data.clear();
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                           FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        DWORD err = GetLastError();
        return absentOK && (err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND);
    }
    BY_HANDLE_FILE_INFORMATION info{};
    bool ok = GetFileInformationByHandle(h, &info) && !info.nFileSizeHigh && info.nFileSizeLow > 0 &&
              info.nFileSizeLow <= maxSize &&
              !(info.dwFileAttributes &
                (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_OFFLINE | FILE_ATTRIBUTE_REPARSE_POINT));
    if (ok) {
        data.resize(info.nFileSizeLow);
        DWORD count = 0;
        ok = ReadFile(h, data.data(), DWORD(data.size()), &count, nullptr) && count == data.size();
    }
    if (ok && metadata)
        *metadata = info;
    CloseHandle(h);
    return ok;
}
inline void appendBytes(Bytes& v, const void* data, size_t n) {
    auto b = static_cast<const BYTE*>(data);
    v.insert(v.end(), b, b + n);
}
inline void appendNumber(Bytes& v, DWORD n) {
    appendBytes(v, &n, sizeof(n));
}
inline void appendString(Bytes& v, const Str& s) {
    appendNumber(v, DWORD(s.size()));
    appendBytes(v, s.data(), s.size() * sizeof(wchar_t));
}
// Keep arguments out of the history file. The digest binds each record to its exact source.
// For links, include the contents too, even if an edit preserves timestamps and size.
inline bool fingerprint(const Entry& e, Digest& output, const Str& stagedLink = {}) {
    Bytes data;
    appendNumber(data, DWORD(e.src));
    appendString(data, e.name);
    appendString(data, e.cmd);
    if (folder(e.src) && extension(e.cmd) == L".lnk") {
        Bytes link;
        BY_HANDLE_FILE_INFORMATION file{};
        if (!local(e.cmd) ||
            !bytesFromFile(stagedLink.empty() ? e.cmd : stagedLink, link, 1024 * 1024, false, &file))
            return false;
        // Recreating the same filename can inherit its previous creation time on rename.
        // Bind to the physical file, last write and content instead.
        appendNumber(data, file.dwVolumeSerialNumber);
        appendNumber(data, file.nFileIndexHigh);
        appendNumber(data, file.nFileIndexLow);
        appendBytes(data, &file.ftLastWriteTime, sizeof(FILETIME));
        data.insert(data.end(), link.begin(), link.end());
    } else
        appendString(data, e.stamp);
    // Windows 10+ provides shared pseudo-handles for one-shot hashing.
    const auto alg = BCRYPT_SHA256_ALG_HANDLE;
    auto rc =
        BCryptHash(alg, nullptr, 0, data.data(), ULONG(data.size()), output.data(), ULONG(output.size()));
    SecureZeroMemory(data.data(), data.size());
    return rc >= 0;
}
enum class ChangeKind : DWORD { Switch, Undo, Restore, Created, Removed };
enum class Recovery { Ready, Already, Missing, Changed, Blocked, Unavailable, Removed };
struct Record {
    ChangeKind kind = ChangeKind::Switch;
    FILETIME time{};
    Source src = User;
    Str name, title;
    Digest signature{};
    Approval before, after;
    bool pending = false;
    Str id() const { return to_wstring(src) + L"|" + lower(name); }
    bool shortcut() const { return kind == ChangeKind::Created || kind == ChangeKind::Removed; }
    bool valid() const {
        if (DWORD(kind) > DWORD(ChangeKind::Removed) || unsigned(src) > unsigned(Shared) || name.empty() ||
            name.size() > 16383 || title.empty() || title.size() > 256 || name.find(L'\0') != Str::npos ||
            title.find(L'\0') != Str::npos)
            return false;
        if (shortcut())
            return src == Personal && extension(name) == L".lnk" &&
                   name.find_first_of(L"\\/:") == Str::npos && before == Approval{} && after == Approval{};
        return transition(before, after);
    }
    Str stamp() const {
        FILETIME local{};
        SYSTEMTIME st{};
        if (!FileTimeToLocalFileTime(&time, &local) || !FileTimeToSystemTime(&local, &st))
            return tr(L"时间未知", L"Unknown time");
        wchar_t text[40] = {};
        swprintf_s(text, L"%04d-%02d-%02d  %02d:%02d:%02d", st.wYear, st.wMonth, st.wDay, st.wHour,
                   st.wMinute, st.wSecond);
        return text;
    }
    Str description() const {
        if (kind == ChangeKind::Created)
            return tr(L"添加快捷方式", L"Added shortcut");
        if (kind == ChangeKind::Removed)
            return tr(L"移除新增快捷方式", L"Removed shortcut");
        Str prefix = kind == ChangeKind::Undo      ? tr(L"撤销  ·  ", L"Undo  ·  ")
                     : kind == ChangeKind::Restore ? tr(L"恢复  ·  ", L"Restore  ·  ")
                                                   : L"";
        return prefix +
               (before.enabled() ? tr(L"开启 → 关闭", L"On → Off") : tr(L"关闭 → 开启", L"Off → On"));
    }
    Recovery status(const Inventory& db) const {
        if (kind == ChangeKind::Removed)
            return Recovery::Removed;
        auto e = db.find(id());
        if (!e)
            return Recovery::Missing;
        if (!e->writable())
            return Recovery::Blocked;
        Digest hash{};
        if (!fingerprint(*e, hash))
            return Recovery::Unavailable;
        if (hash != signature)
            return Recovery::Changed;
        if (!shortcut() && e->state == before)
            return Recovery::Already;
        if (!(e->state == after))
            return Recovery::Changed;
        return Recovery::Ready;
    }
};
inline Str recoveryLabel(Recovery state, const Record& rec) {
    switch (state) {
    case Recovery::Ready:
        return rec.shortcut()         ? tr(L"撤销添加", L"Undo add")
               : rec.before.enabled() ? tr(L"恢复开启", L"Restore on")
                                      : tr(L"恢复关闭", L"Restore off");
    case Recovery::Already:
        return tr(L"已是原状态", L"Restored");
    case Recovery::Missing:
        return tr(L"未找到此项", L"Not found");
    case Recovery::Changed:
        return tr(L"记录已变化", L"Changed");
    case Recovery::Blocked:
        return tr(L"当前只读", L"Read-only");
    case Recovery::Removed:
        return tr(L"已移除", L"Removed");
    default:
        return tr(L"无法核对", L"Unavailable");
    }
}
inline HMODULE cryptLibrary() {
    static const HMODULE lib = LoadLibraryExW(L"crypt32.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    return lib;
}
struct HistoryStore {
    static constexpr DWORD limit = 100, maxFile = 6 * 1024 * 1024, magic = 0x31485253;
    Str path;
    vector<Record> records;
    Bytes image;
    bool failed = false;
    static bool protect(const Bytes& in, Bytes& out, bool encrypt) {
        DATA_BLOB src{DWORD(in.size()), const_cast<BYTE*>(in.data())}, dest{};
        static const auto seal =
            systemExport<decltype(&CryptProtectData)>(cryptLibrary(), "CryptProtectData");
        static const auto open =
            systemExport<decltype(&CryptUnprotectData)>(cryptLibrary(), "CryptUnprotectData");
        if (!seal || !open)
            return false;
        BOOL ok =
            encrypt ? seal(&src, L"StartupTray", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &dest)
                    : open(&src, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &dest);
        if (!ok)
            return false;
        if (dest.cbData > 0 && dest.cbData <= maxFile)
            out.assign(dest.pbData, dest.pbData + dest.cbData);
        else
            ok = FALSE;
        SecureZeroMemory(dest.pbData, dest.cbData);
        LocalFree(dest.pbData);
        return ok;
    }
    static bool pack(const vector<Record>& rows, Bytes& out) {
        if (rows.size() > limit + 1)
            return false;
        Bytes plain;
        appendNumber(plain, magic);
        appendNumber(plain, DWORD(rows.size()));
        for (const auto& r : rows) {
            if (!r.valid())
                return false;
            appendNumber(plain, DWORD(r.kind));
            appendNumber(plain, DWORD(r.src));
            appendNumber(plain, r.pending ? 1 : 0);
            appendBytes(plain, &r.time, sizeof(FILETIME));
            appendString(plain, r.name);
            appendString(plain, r.title);
            appendBytes(plain, r.signature.data(), r.signature.size());
            appendString(plain, encode(r.before));
            appendString(plain, encode(r.after));
        }
        return protect(plain, out, true);
    }
    static bool unpack(const Bytes& encoded, vector<Record>& dest) {
        Bytes plain;
        if (!protect(encoded, plain, false))
            return false;
        size_t at = 0;
        auto take = [&](void* target, size_t size) {
            if (size > plain.size() - at)
                return false;
            std::memcpy(target, plain.data() + at, size);
            at += size;
            return true;
        };
        auto number = [&](DWORD& n) { return take(&n, sizeof(n)); };
        auto str = [&](Str& s, DWORD max) {
            DWORD size = 0;
            if (!number(size) || size > max)
                return false;
            s.resize(size);
            return take(s.data(), sizeof(wchar_t) * size);
        };
        DWORD tag = 0, count = 0;
        if (!number(tag) || tag != magic || !number(count) || count > limit + 1)
            return false;
        vector<Record> parsed;
        for (DWORD i = 0; i < count; ++i) {
            Record r;
            DWORD kind, source, pending;
            Str before, after;
            if (!number(kind) || kind > DWORD(ChangeKind::Removed) || !number(source) || source > Shared ||
                !number(pending) || pending > 1 || !take(&r.time, sizeof(FILETIME)) || !str(r.name, 16383) ||
                !str(r.title, 256) || !take(r.signature.data(), r.signature.size()) || !str(before, 24) ||
                !str(after, 24))
                return false;
            r.kind = ChangeKind(kind);
            r.src = Source(source);
            r.pending = pending != 0;
            r.before = decode(before);
            r.after = decode(after);
            if (!r.valid())
                return false;
            parsed.push_back(std::move(r));
        }
        if (at != plain.size())
            return false;
        dest.swap(parsed);
        return true;
    }
    bool start(Str file = {}) {
        if (file.empty()) {
            auto dir = known(FOLDERID_LocalAppData);
            if (!dir.empty())
                file = dir + L"\\StartupTray\\history-v1.dat";
        }
        path = file;
        records.clear();
        image.clear();
        failed = path.empty() || !bytesFromFile(path, image, maxFile, true) ||
                 (!image.empty() && !unpack(image, records));
        return !failed;
    }
    bool persist(const vector<Record>& rows) {
        if (path.empty() || failed)
            return false;
        auto dir = path.substr(0, path.find_last_of(L'\\'));
        if (!CreateDirectoryW(dir.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
            return false;
        Bytes encoded, existing;
        if (!pack(rows, encoded) || !bytesFromFile(path, existing, maxFile, true) || image != existing)
            return false;
        Str temp =
            path + L"." + to_wstring(GetCurrentProcessId()) + L"." + to_wstring(GetTickCount64()) + L".tmp";
        HANDLE h =
            CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE)
            return false;
        DWORD n = 0;
        bool ok = WriteFile(h, encoded.data(), DWORD(encoded.size()), &n, nullptr) && n == encoded.size() &&
                  FlushFileBuffers(h);
        CloseHandle(h);
        Bytes verify;
        vector<Record> decoded;
        ok = ok && bytesFromFile(temp, verify, maxFile) && encoded == verify && unpack(verify, decoded);
        if (!ok || !MoveFileExW(temp.c_str(), path.c_str(),
                                MOVEFILE_WRITE_THROUGH | (image.empty() ? 0 : MOVEFILE_REPLACE_EXISTING))) {
            DeleteFileW(temp.c_str());
            return false;
        }
        image.swap(encoded);
        records = rows;
        return true;
    }
    DWORD begin(ChangeKind action, const Entry& e, const Approval& after, const Str& title,
                const Str& stagedLink = {}) {
        Record r;
        r.kind = action;
        r.src = e.src;
        r.name = e.name;
        r.title = clean(title).substr(0, 256);
        if (r.title.empty())
            r.title = tr(L"未命名应用", L"Unnamed app");
        r.before = e.state;
        r.after = after;
        r.pending = true;
        GetSystemTimeAsFileTime(&r.time);
        if (!fingerprint(e, r.signature, stagedLink))
            return backupFailed;
        vector<Record> next = records;
        if (next.size() > limit)
            next.erase(next.begin());
        next.push_back(std::move(r));
        if (!persist(next)) {
            failed = true;
            return backupFailed;
        }
        return 0;
    }
    // A crash leaves a readable pending pre-image. Nothing is automatically replayed.
    DWORD finish(DWORD operation) {
        if (records.empty() || !records.back().pending)
            return historyIncomplete;
        auto next = records;
        if (operation == ERROR_WRITE_FAULT)
            return operation;
        if (operation)
            next.pop_back();
        else
            next.back().pending = false;
        if (next.size() > limit)
            next.erase(next.begin());
        if (!persist(next)) {
            failed = true;
            return historyIncomplete;
        }
        return operation;
    }
};
} // namespace st
