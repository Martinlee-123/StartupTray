#pragma once
#include "delay.hpp"

namespace st {
inline ULONGLONG ticksOf(FILETIME ft) {
    return (ULONGLONG(ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
}
inline FILETIME nowUTC() {
    FILETIME t{};
    GetSystemTimeAsFileTime(&t);
    return t;
}
inline Str localStamp(FILETIME time) {
    Record r;
    r.time = time;
    return r.stamp();
}
inline bool atomicReplace(const Str& path, const Bytes& data, const Bytes& prior) {
    if (path.empty() || data.empty() || data.size() > HistoryStore::maxFile)
        return false;
    auto dir = path.substr(0, path.find_last_of(L'\\'));
    if (!CreateDirectoryW(dir.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
        return false;
    const Str tmp =
        path + L"." + to_wstring(GetCurrentProcessId()) + L"." + to_wstring(GetTickCount64()) + L".tmp";
    HANDLE f =
        CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE)
        return false;
    DWORD n = 0;
    bool ok =
        WriteFile(f, data.data(), DWORD(data.size()), &n, nullptr) && n == data.size() && FlushFileBuffers(f);
    CloseHandle(f);
    Bytes check;
    ok = ok && bytesFromFile(tmp, check, HistoryStore::maxFile) && check == data &&
         bytesFromFile(path, check, HistoryStore::maxFile, true) && check == prior;
    if (!ok || !MoveFileExW(tmp.c_str(), path.c_str(),
                            MOVEFILE_WRITE_THROUGH | (prior.empty() ? 0 : MOVEFILE_REPLACE_EXISTING))) {
        DeleteFileW(tmp.c_str());
        return false;
    }
    return true;
}
enum class Delta : DWORD { Added, Removed, Enabled, Disabled, Replaced };
inline const wchar_t* titleOf(Delta kind) {
    switch (kind) {
    case Delta::Added:
        return tr(L"新增启动项", L"Added");
    case Delta::Removed:
        return tr(L"启动项消失", L"Removed");
    case Delta::Enabled:
        return tr(L"重新开启", L"Re-enabled");
    case Delta::Disabled:
        return tr(L"已关闭", L"Disabled");
    default:
        return tr(L"启动来源有变", L"Source changed");
    }
}
struct Mark {
    Source src = User;
    Str name;
    Digest digest{};
    Approval state;
    Str id() const { return to_wstring(src) + L"|" + lower(name); }
    bool same(const Entry& e) const {
        Digest d{};
        return e.id() == id() && fingerprint(e, d) && d == digest;
    }
};
struct Observed {
    Mark value;
    FILETIME time{};
    Delta kind = Delta::Added;
    bool own = false;
    Approval before;
    bool rebound() const { return kind == Delta::Enabled && !own; }
    bool reversible(const Entry& e) const {
        return (kind == Delta::Disabled || kind == Delta::Enabled) && !all(value.src) && e.writable() &&
               value.state == e.state && transition(value.state, before) && value.same(e);
    }
};
struct Snapshot {
    static constexpr size_t capacity = 10000, limit = 250;
    using Items = std::map<Str, Mark>;
    Items items;
    DWORD knownMask = 0;
    vector<Observed> log;
    FILETIME time{};
    static DWORD collect(const Inventory& db, Items& out, bool picture, std::set<Str>* uncertain = nullptr) {
        // A missing source and a single unreadable approval are different.
        // Preserve old values for the latter without hiding its readable siblings.
        std::set<Str> ignored;
        auto& unknown = uncertain ? *uncertain : ignored;
        DWORD valid = 31 & ~db.incomplete;
        if (!db.issues.empty() && !db.incomplete)
            return 0;
        for (const auto& e : db.entries) {
            if (!picture && !(valid & (1u << e.src)))
                continue;
            auto id = e.id();
            Mark x{e.src, e.name, {}, e.state};
            if (!e.state.known() || unknown.count(id) || !fingerprint(e, x.digest) ||
                !out.emplace(id, std::move(x)).second) {
                unknown.insert(id);
                out.erase(id);
            }
        }
        if (out.size() > capacity) {
            out.clear();
            return 0;
        }
        return valid;
    }
    bool encodeData(Bytes& data, bool picture) const {
        if (items.size() > capacity || log.size() > limit)
            return false;
        Bytes raw;
        appendNumber(raw, picture ? 0x31504353 : 0x314c5453);
        appendNumber(raw, knownMask);
        appendBytes(raw, &time, sizeof(time));
        appendNumber(raw, DWORD(items.size()));
        appendNumber(raw, DWORD(log.size()));
        auto mark = [&](const Mark& x) {
            appendNumber(raw, x.src);
            appendString(raw, x.name);
            appendBytes(raw, x.digest.data(), x.digest.size());
            appendString(raw, encode(x.state));
        };
        for (auto& pair : items) {
            mark(pair.second);
            if (raw.size() > HistoryStore::maxFile)
                return false;
        }
        for (auto& e : log) {
            mark(e.value);
            appendBytes(raw, &e.time, sizeof(e.time));
            appendNumber(raw, DWORD(e.kind));
            appendNumber(raw, e.own);
            appendString(raw, encode(e.before));
        }
        return raw.size() < HistoryStore::maxFile && HistoryStore::protect(raw, data, true);
    }
    bool decodeData(const Bytes& data, bool picture) {
        Bytes raw;
        if (!HistoryStore::protect(data, raw, false))
            return false;
        size_t i = 0;
        auto read = [&](void* p, size_t n) {
            if (n > raw.size() - i)
                return false;
            std::memcpy(p, raw.data() + i, n);
            i += n;
            return true;
        };
        auto number = [&](DWORD& n) { return read(&n, sizeof(n)); };
        auto string = [&](Str& s, DWORD cap) {
            DWORD n = 0;
            if (!number(n) || !n || n > cap)
                return false;
            s.resize(n);
            return read(s.data(), n * sizeof(wchar_t)) && s.find(L'\0') == Str::npos;
        };
        auto flag = [&](Approval& a) {
            Str s;
            if (!string(s, 24))
                return false;
            a = decode(s);
            return a.known() && encode(a) == s;
        };
        auto value = [&](Mark& x) {
            DWORD k = 0;
            if (!number(k) || k > Shared)
                return false;
            x.src = Source(k);
            return string(x.name, 16383) && read(x.digest.data(), x.digest.size()) && flag(x.state);
        };
        DWORD type = 0, n = 0, m = 0;
        Snapshot next;
        if (!number(type) || type != (picture ? 0x31504353u : 0x314c5453u) || !number(next.knownMask) ||
            next.knownMask > 31 || !read(&next.time, sizeof(time)) || !number(n) || n > capacity ||
            !number(m) || m > limit || (picture && m))
            return false;
        for (DWORD k = 0; k < n; k++) {
            Mark x;
            if (!value(x) || !next.items.emplace(x.id(), x).second)
                return false;
        }
        for (DWORD k = 0; k < m; k++) {
            Observed e;
            DWORD kind = 0, own = 0;
            if (!value(e.value) || !read(&e.time, sizeof(time)) || !number(kind) ||
                kind > DWORD(Delta::Replaced) || !number(own) || own > 1 || !flag(e.before))
                return false;
            e.kind = Delta(kind);
            e.own = own;
            // External state families may change. Such events are observable,
            // but reversible() still requires compatible approval formats.
            if ((e.kind == Delta::Enabled || e.kind == Delta::Disabled) &&
                (e.before.enabled() == e.value.state.enabled() ||
                 (e.kind == Delta::Enabled) != e.value.state.enabled()))
                return false;
            next.log.push_back(std::move(e));
        }
        if (i != raw.size())
            return false;
        *this = std::move(next);
        return true;
    }
};
struct Archive {
    bool picture = false, failed = false, memory = false;
    Str path;
    Bytes previous;
    Snapshot data;
    bool open(Str file, bool isPicture = false) {
        path = std::move(file);
        picture = isPicture;
        data = {};
        previous.clear();
        failed = path.empty() || !bytesFromFile(path, previous, HistoryStore::maxFile, true) ||
                 (!previous.empty() && !data.decodeData(previous, picture));
        return !failed;
    }
    bool save(Snapshot s) {
        if (failed || s.items.size() > Snapshot::capacity)
            return false;
        if (!memory) {
            Bytes out;
            Snapshot check;
            if (!s.encodeData(out, picture) || !check.decodeData(out, picture) ||
                !atomicReplace(path, out, previous)) {
                failed = true;
                return false;
            }
            previous.swap(out);
        }
        data = std::move(s);
        return true;
    }
    bool capture(const Inventory& db) {
        Snapshot s;
        s.knownMask = Snapshot::collect(db, s.items, true);
        s.time = nowUTC();
        if (s.items.empty())
            return false;
        return save(std::move(s));
    }
};
struct Timeline {
    Archive archive, backup;
    int recentOn = 0, recentNew = 0;
    bool lastPartial = false, active = false;
    void start(const Str& dir, bool demo) {
        active = true;
        archive.memory = backup.memory = demo;
        if (demo) {
            backup.picture = true;
            return;
        }
        archive.open(dir + L"\\activity-v1.dat");
        backup.open(dir + L"\\snapshot-v1.dat", true);
    }
    bool observe(const Inventory& db, const vector<Record>& journal, std::set<Str>* added = nullptr) {
        recentOn = recentNew = 0;
        if (!active || archive.failed)
            return false;
        Snapshot::Items current;
        std::set<Str> unknown;
        DWORD valid = Snapshot::collect(db, current, false, &unknown);
        lastPartial = valid != 31 || !unknown.empty();
        if (!valid)
            return false;
        auto& old = archive.data;
        auto now = nowUTC();
        vector<Observed> changes;
        bool differs = (valid & ~old.knownMask) != 0;
        auto emit = [&](Delta kind, const Mark& x, Approval before) {
            auto id = x.id();
            bool own = false;
            for (auto j = journal.rbegin(); j != journal.rend(); ++j) {
                if (j->pending || ticksOf(j->time) <= ticksOf(old.time) || ticksOf(j->time) > ticksOf(now) ||
                    j->id() != id)
                    continue;
                own =
                    j->signature == x.digest && ((kind == Delta::Added && j->kind == ChangeKind::Created) ||
                                                 (kind == Delta::Removed && j->kind == ChangeKind::Removed) ||
                                                 ((kind == Delta::Enabled || kind == Delta::Disabled) &&
                                                  !j->shortcut() && j->after == x.state));
                break;
            }
            changes.push_back({x, now, kind, own, before});
            differs = true;
        };
        for (auto& [key, x] : current) {
            if (!(old.knownMask & (1u << x.src)))
                continue;
            auto it = old.items.find(key);
            if (it == old.items.end()) {
                emit(Delta::Added, x, {});
                continue;
            }
            const auto& p = it->second;
            if (p.digest != x.digest)
                emit(Delta::Replaced, x, p.state);
            else if (p.state.enabled() != x.state.enabled())
                emit(x.state.enabled() ? Delta::Enabled : Delta::Disabled, x, p.state);
            else if (!(p.state == x.state))
                differs = true;
        }
        for (const auto& [key, x] : old.items) {
            if (!(valid & (1u << x.src)) || unknown.count(key))
                current.emplace(key, x);
            else if (!current.count(key))
                emit(Delta::Removed, x, x.state);
        }
        if (!differs)
            return false;
        Snapshot next;
        next.knownMask = old.knownMask | valid;
        next.time = now;
        next.items = std::move(current);
        next.log = old.log;
        next.log.insert(next.log.end(), changes.begin(), changes.end());
        if (next.log.size() > Snapshot::limit)
            next.log.erase(next.log.begin(), next.log.end() - Snapshot::limit);
        if (!archive.save(std::move(next)))
            return false;
        // Commit unread changes only after the archive passed verification.
        for (auto& entry : changes) {
            if (entry.kind == Delta::Added && !entry.own) {
                if (!added || added->insert(entry.value.id()).second)
                    ++recentNew;
            } else if (entry.kind == Delta::Enabled && !entry.own) {
                ++recentOn;
            } else if (entry.kind == Delta::Removed && added) {
                added->erase(entry.value.id());
            }
        }
        return !changes.empty();
    }
    int prepare(const Model& m, const Delays& delays, Profiles& restore) const {
        restore.plan.clear();
        restore.changes = 0;
        if (backup.failed || !ticksOf(backup.data.time))
            return 0;
        int skipped = 0;
        std::map<Str, const Entry*> found;
        for (auto& e : m.db.entries)
            if (!found.emplace(e.id(), &e).second)
                found[e.id()] = nullptr;
        for (const auto& [id, mark] : backup.data.items) {
            auto it = found.find(id);
            if (it == found.end() || !it->second || (m.db.incomplete & (1u << mark.src)) ||
                !mark.same(*it->second)) {
                ++skipped;
                continue;
            }
            auto& e = *it->second;
            if (e.state.known() && e.state.enabled() == mark.state.enabled())
                continue;
            if (delays.get(id) || !transition(e.state, mark.state) ||
                !profileAllowed(e, healthOf(e, m.demo))) {
                ++skipped;
                continue;
            }
            Decision d;
            d.item = e;
            d.eligible = true;
            d.signature = mark.digest;
            d.choice = mark.state.enabled();
            d.desired = mark.state;
            d.exact = true;
            restore.plan.push_back(std::move(d));
            ++restore.changes;
        }
        return skipped;
    }
};
} // namespace st
