#pragma once
#include "startup.hpp"
namespace st {
// Only watch sources already readable by this user. Wait on native change notifications
// alongside the window message queue, without repeated inventory scans while idle.
struct StartupWatcher {
    struct SourceWatch {
        Source source = User;
        HKEY key = nullptr;
        HANDLE event = nullptr;
        std::set<Str> knownIds;
        bool dirty = false;
        void close() {
            if (key)
                RegCloseKey(key);
            if (event) {
                if (folder(source))
                    FindCloseChangeNotification(event);
                else
                    CloseHandle(event);
            }
            key = nullptr;
            event = nullptr;
            knownIds.clear();
            dirty = false;
        }
        ~SourceWatch() { close(); }
        bool arm() {
            if (folder(source)) {
                if (event)
                    return FindNextChangeNotification(event) != FALSE;
                Str dir = known(source == Personal ? FOLDERID_Startup : FOLDERID_CommonStartup);
                if (dir.empty())
                    return false;
                event = FindFirstChangeNotificationW(
                    dir.c_str(), FALSE, FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_LAST_WRITE);
                if (event == INVALID_HANDLE_VALUE)
                    event = nullptr;
                return event != nullptr;
            }
            if (!key && RegOpenKeyExW(hive(source), runKey, 0,
                                      KEY_NOTIFY | (source == Machine32 ? KEY_WOW64_32KEY : KEY_WOW64_64KEY),
                                      &key) != ERROR_SUCCESS)
                return false;
            if (!event)
                event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
            return event && RegNotifyChangeKeyValue(key, FALSE, REG_NOTIFY_CHANGE_LAST_SET, event, TRUE) ==
                                ERROR_SUCCESS;
        }
        bool collect(std::set<Str>& result) const {
            Inventory db;
            scanSource(db, source);
            if (!db.issues.empty())
                return false;
            for (const auto& e : db.entries)
                result.insert(e.id());
            return true;
        }
    };
    std::array<SourceWatch, 5> sources;
    struct ApprovalWatch {
        HKEY key = nullptr;
        HANDLE event = nullptr;
        bool arm() {
            return key && event &&
                   RegNotifyChangeKeyValue(key, TRUE, REG_NOTIFY_CHANGE_LAST_SET | REG_NOTIFY_CHANGE_NAME,
                                           event, TRUE) == ERROR_SUCCESS;
        }
        void close() {
            if (key)
                RegCloseKey(key);
            key = nullptr;
            if (event)
                CloseHandle(event);
            event = nullptr;
        }
        ~ApprovalWatch() { close(); }
        void start(Source s) {
            close();
            Str parent = approved;
            parent.pop_back();
            if (RegOpenKeyExW(hive(s), parent.c_str(), 0, KEY_NOTIFY | KEY_WOW64_64KEY, &key))
                return;
            event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
            if (!arm())
                close();
        }
    };
    ApprovalWatch perUser, system;
    std::array<HANDLE, 7> events{};
    DWORD count = 0;
    DWORD approvalCount() const { return int(perUser.event != nullptr) + int(system.event != nullptr); }
    DWORD sourceCount() const { return count - approvalCount(); }
    void rebuild() {
        count = 0;
        for (auto& s : sources)
            if (s.event)
                events[count++] = s.event;
        for (auto w : {&perUser, &system})
            if (w->event)
                events[count++] = w->event;
    }
    bool watch(Source src) {
        auto& s = sources[src];
        s.close();
        s.source = src;
        bool ok = s.arm() && s.collect(s.knownIds);
        if (!ok)
            s.close();
        rebuild();
        return ok;
    }
    void start() {
        for (auto s : {User, Personal, Machine, Machine32, Shared})
            watch(s);
        perUser.start(User);
        system.start(Machine);
        rebuild();
    }
    // Repair only missing subscriptions. Rebuilding a healthy watch could swallow a pending change.
    void retrySource(Source src) {
        if (!sources[src].event)
            watch(src);
    }
    void retryMissing() {
        for (auto src : {User, Personal, Machine, Machine32, Shared})
            retrySource(src);
        if (!perUser.event)
            perUser.start(User);
        if (!system.event)
            system.start(Machine);
        rebuild();
    }
    void stop() {
        perUser.close();
        system.close();
        for (auto& s : sources)
            s.close();
        rebuild();
    }
    void signal(DWORD index) {
        if (index >= count)
            return;
        for (auto w : {&perUser, &system})
            if (w->event == events[index]) {
                if (!w->arm()) {
                    w->close();
                    rebuild();
                }
                return;
            }
        for (auto& s : sources)
            if (s.event == events[index]) {
                if (!s.arm()) {
                    s.close();
                    rebuild();
                } else
                    s.dirty = true;
                break;
            }
    }
    int process(std::set<Str>& unread) {
        int added = 0;
        for (auto& s : sources) {
            if (!s.dirty)
                continue;
            s.dirty = false;
            std::set<Str> ids;
            if (!s.collect(ids))
                continue; // Keep the previous snapshot on partial reads.
            for (auto& id : ids)
                if (!s.knownIds.count(id) && unread.insert(id).second)
                    ++added;
            for (auto& id : s.knownIds)
                if (!ids.count(id))
                    unread.erase(id);
            s.knownIds.swap(ids);
        }
        return added;
    }
};
} // namespace st
