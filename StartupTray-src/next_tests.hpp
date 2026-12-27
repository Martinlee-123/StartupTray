#pragma once
static void nextTests() {
    sampleApps(app.model);
    app.full = true;
    app.section = Screen::home;
    app.profiles = Profiles{};
    app.delays = Delays{};
    app.timeline = {};
    app.initDesk(false);
    auto& m = app.model;
    auto& t = app.timeline;
    CHECK(t.archive.data.log.size() == 3 && t.recentOn == 1 && t.recentNew == 1);
    app.read();
    app.notify(L"");
    app.key('L', true, false);
    CHECK(app.workspace() && app.tab == Screen::LogTab);
    frame(L"Timeline.png", 940, 632, 120, false);
    click(SelectLog, 2);
    CHECK(app.rows.size() == 1);
    int index = app.rows.front();
    CHECK(t.archive.data.log[index].rebound());
    frame(nullptr, 655, 391, 144, true);
    click(RevertDelta, index);
    CHECK(!m.db.entries[7].state.enabled());
    CHECK(t.archive.data.log.back().own);
    app.act({SelectLog, 0});
    frame(nullptr, 920, 670, 96, false);
    click(RecoverAll);
    CHECK(m.db.entries[7].state.enabled());
    app.act({Capture});
    CHECK(t.backup.data.items.size() == 16);
    Inventory partial = m.db;
    partial.entries.clear();
    partial.incomplete = 1;
    auto count = t.archive.data.log.size();
    CHECK(!t.observe(partial, {}));
    CHECK(t.archive.data.log.size() == count && t.archive.data.items.size() == 16);
    auto ext = m.db;
    ext.entries[2].cmd += L" /new";
    CHECK(t.observe(ext, {}) && t.archive.data.log.back().kind == Delta::Replaced);
    ext.entries.erase(ext.entries.begin() + 1);
    CHECK(t.observe(ext, {}) && t.archive.data.log.back().kind == Delta::Removed);
    Str dir = L".\\timeline-" + to_wstring(GetCurrentProcessId()) + L"-" + to_wstring(GetTickCount64());
    CHECK(CreateDirectoryW(dir.c_str(), nullptr));
    Timeline test;
    test.start(dir, false);
    CHECK(!test.observe(m.db, {}) && !test.archive.failed && test.archive.data.items.size() == 16);
    CHECK(test.backup.capture(m.db));
    Timeline next;
    next.start(dir, false);
    CHECK(next.backup.data.items.size() == 16 && next.archive.data.log.empty());
    CHECK(next.observe(ext, {}) && next.archive.data.log.size() == 2);
    CHECK(!test.observe(ext, {}) && test.archive.failed);
    Timeline third;
    third.start(dir, false);
    CHECK(third.archive.data.log.size() == 2);
    CHECK(!third.archive.data.decodeData(third.archive.previous, true));
    auto corrupt = third.archive.previous;
    corrupt.resize(12);
    Snapshot tmp;
    CHECK(!tmp.decodeData(corrupt, false));
    CHECK(DeleteFileW(third.archive.path.c_str()) && DeleteFileW(third.backup.path.c_str()));
    PreferenceFile settings;
    Str path = dir + L"\\preferences.dat";
    CHECK(settings.load(path, true));
    Preferences originalSettings{3, 1, true, 2, true, true};
    CHECK(settings.save(originalSettings));
    SavedNames malformed;
    malformed.path = path;
    CHECK(malformed.save({L"x|invalid"}));
    PreferenceFile repaired;
    CHECK(repaired.load(path, true) && repaired.recovered &&
          repaired.value.encodePrefs() == originalSettings.encodePrefs());
    WIN32_FIND_DATAW fd{};
    HANDLE archived = FindFirstFileW((path + L".damaged-*").c_str(), &fd);
    CHECK(archived != INVALID_HANDLE_VALUE);
    FindClose(archived);
    CHECK(DeleteFileW((dir + L"\\" + fd.cFileName).c_str()));
    CHECK(DeleteFileW(path.c_str()) && DeleteFileW((path + L".last-good").c_str()) &&
          RemoveDirectoryW(dir.c_str()));
    auto demoItem = m.db.entries[0];
    CHECK(signatureLabel(demoItem, true) == tr(L"示例，未验证签名", L"Sample, not checked"));
    Entry own{User, L"Self", L"\"" + exePath() + L"\""};
    auto sign = signatureLabel(own, false);
    CHECK(!sign.empty() && sign != tr(L"无法调用本机签名服务", L"Local signature service unavailable"));
    const auto dialogs = LoadLibraryExW(L"comdlg32.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    CHECK(dialogs && systemExport<decltype(&GetOpenFileNameW)>(dialogs, "GetOpenFileNameW"));
    FreeLibrary(dialogs);
    Inventory ownInventory;
    ownInventory.entries.push_back(own);
    Audit self;
    CHECK(self.sample(ownInventory, false) && self.samples.count(lower(exePath())) == 1);
    CHECK(self.samples.at(lower(exePath())).ram > 0);
    Sleep(275);
    CHECK(self.sample(ownInventory, false));
    CHECK(self.samples.at(lower(exePath())).tenths >= 0);
    puts("PASS settings rescue, offline signature and own-process resource sampling.");
    Profiles mode;
    mode.mode = 2;
    mode.refresh(m, {});
    auto prior = m.db.entries;
    int done = 0;
    mode.failAt = 2;
    CHECK(mode.run(nullptr, m, done) == ERROR_CANCELLED && done == 0 && mode.rolledBack == 2);
    for (size_t i = 0; i < prior.size(); i++)
        CHECK(prior[i].state == m.db.entries[i].state);
    Audit audit;
    ext.entries.push_back(ext.entries.front());
    CHECK(audit.sample(ext, true) && audit.duplicateCount == 1 && audit.copies(ext.entries[0]) == 2);
    app.act({Desk, Screen::HealthTab});
    frame(nullptr, 925, 720, 96, false);
    click(ReadImpact);
    frame(nullptr, 925, 710, 96, false);
    for (int mode : {1, 2, 0}) {
        click(SortUsage, mode);
        CHECK(app.usageOrder == mode && !app.rows.empty());
        if (mode) {
            ULONGLONG previous = ~ULONGLONG(0);
            bool missing = false;
            for (int i : app.rows) {
                const auto& entry = app.model.db.entries[i];
                auto sample = app.audit.samples.find(lower(appPath(entry)));
                if (sample == app.audit.samples.end() || !sample->second.count) {
                    missing = true;
                    continue;
                }
                auto value = mode == 1 ? sample->second.cpu : sample->second.ram;
                CHECK(!missing && value <= previous);
                previous = value;
            }
        }
        frame(mode == 1 ? L"Impact.png" : nullptr, 925, 710, 96, false);
    }
    click(Desk, Screen::AlertsTab);
    CHECK(app.workspace() && app.tab == Screen::AlertsTab && app.rows.empty());
    frame(L"Alerts.png", 970, 705, 96, false);
    click(Desk, Screen::SourcesTab);
    CHECK(app.workspace() && app.tab == Screen::SourcesTab && app.rows.empty());
    frame(L"Sources.png", 970, 705, 96, false);
    const auto original = app.model.db;
    app.model.db.incomplete |= 1u << User;
    app.model.db.denied |= 1u << User;
    app.model.db.sourceError[User] = ERROR_ACCESS_DENIED;
    frame(nullptr, 655, 390, 192, true);
    CHECK(app.sourceFraction() == L"4/5");
    app.model.db = original;
    click(Desk, Screen::AlertsTab);
    CHECK(app.tab == Screen::AlertsTab);
    frame(nullptr, 655, 390, 144, true);
    click(SelectLog, 2);
    CHECK(app.workspace() && app.tab == Screen::LogTab && app.logFilter == 2);
    app.logFilter = 0;
    app.updateRows();
    app.notify(L"");
    frame(L"Timeline-Dark.png", 917, 705, 120, true);
    for (bool en : {true, false}) {
        useEnglish = en;
        for (int dpi : {96, 120, 144, 192}) {
            app.roll(0);
            frame(nullptr, 655, 390, dpi, false);
            app.roll(app.maxOffset());
            frame(nullptr, 720, 453, dpi, true);
        }
    }
    app.timeline = {};
    app.audit = {};
    app.section = Screen::home;
    app.updateRows();
    puts("PASS activity diffs across restarts, partial reads, local snapshot restoration, conflicts, "
         "rollback, duplicate targets and resource samples.");
}
