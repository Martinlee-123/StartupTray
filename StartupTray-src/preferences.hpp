#pragma once
#include "model.hpp"
namespace st {
struct Preferences {
    int language = 0, appearance = 0;
    bool openManager = false;
    int accent = 0;
    bool compact = false, glass = false;
    bool english() const { return language == 0 ? systemEnglish() : language == 2; }
    bool traditional() const {
        const auto lang = GetUserDefaultUILanguage();
        return language == 3 || (!language && (lang == 0x0404 || lang == 0x0c04 || lang == 0x1404));
    }
    bool night(bool systemDark) const { return appearance == 0 ? systemDark : appearance == 2; }
    bool valid() const {
        return language >= 0 && language <= 3 && appearance >= 0 && appearance <= 2 && accent >= 0 &&
               accent <= 2;
    }
    vector<Str> encodePrefs() const {
        return {L"L|" + to_wstring(language), L"T|" + to_wstring(appearance), openManager ? L"P|1" : L"P|0",
                L"A|" + to_wstring(accent),   compact ? L"C|1" : L"C|0",      glass ? L"G|1" : L"G|0"};
    }
};
struct PreferenceFile {
    SavedNames storage;
    Preferences value;
    bool failed = false, recovered = false, backupEnabled = false, backupFailed = false;
    static bool parse(SavedNames& file, Preferences& p) {
        if (!file.load())
            return false;
        if (!file.configured)
            return true;
        const auto& f = file.ids;
        if (f.size() != 3 && f.size() != 6)
            return false;
        for (auto& v : f)
            if (v.size() != 3)
                return false;
        p = {int(f[0][2] - L'0'), int(f[1][2] - L'0'), f[2] == L"P|1"};
        if (f.size() == 6) {
            p.accent = f[3][2] - L'0';
            p.compact = f[4] == L"C|1";
            p.glass = f[5] == L"G|1";
        }
        auto expected = p.encodePrefs();
        expected.resize(f.size());
        return p.valid() && f == expected;
    }
    bool load(Str path = {}, bool useBackup = false) {
        SavedNames fresh;
        backupEnabled = path.empty() || useBackup;
        if (path.empty())
            fresh.start(L"settings-v1.dat");
        else
            fresh.path = path;
        Preferences next;
        failed = true;
        recovered = backupFailed = false;
        if (!parse(fresh, next)) {
            if (!backupEnabled || fresh.path.empty())
                return false;
            DWORD attrs = GetFileAttributesW(fresh.path.c_str());
            if (attrs == INVALID_FILE_ATTRIBUTES ||
                attrs & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_OFFLINE))
                return false;
            SavedNames fallback;
            fallback.path = fresh.path + L".last-good";
            next = {};
            if (!parse(fallback, next) || !fallback.configured)
                return false;
            Str old = fresh.path + L".damaged-" + to_wstring(GetTickCount64());
            if (!MoveFileExW(fresh.path.c_str(), old.c_str(), MOVEFILE_WRITE_THROUGH))
                return false;
            fresh.ids.clear();
            fresh.configured = false;
            if (!fresh.save(next.encodePrefs())) {
                MoveFileExW(old.c_str(), fresh.path.c_str(), MOVEFILE_WRITE_THROUGH);
                return false;
            }
            recovered = true;
        }
        value = next;
        storage = std::move(fresh);
        failed = false;
        return true;
    }
    bool save(Preferences next) {
        if (failed || !next.valid())
            return false;
        if (!storage.unchanged()) {
            failed = true;
            return false;
        }
        if (!storage.save(next.encodePrefs()))
            return false;
        value = next;
        if (backupEnabled) {
            SavedNames backup;
            backup.path = storage.path + L".last-good";
            backupFailed = !backup.save(next.encodePrefs());
        }
        return true;
    }
};
} // namespace st
