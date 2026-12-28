#pragma once
static void featureTests() {
    sampleApps(app.model);
    app.model.history.clear();
    app.unread.clear();
    app.full = true;
    app.initDesk(false);
    app.section = Screen::home;
    app.read(true);
    CHECK(app.hotkey.simulated && app.firstUse);
    CHECK(!QuickKey::valid(MAKEWORD('P', HOTKEYF_CONTROL)));
    auto code = MAKEWORD('Y', HOTKEYF_CONTROL | HOTKEYF_ALT);
    CHECK(QuickKey::valid(code) && app.hotkey.change(code) && app.hotkey.name() == L"Ctrl+Alt+Y");
    CHECK(!app.hotkey.live && !app.hotkey.change(MAKEWORD('Y', HOTKEYF_ALT)) && app.hotkey.value == code);
    HWND h = CreateDialogParamW(app.inst, MAKEINTRESOURCEW(102), app.details, QuickKey::dialog,
                                reinterpret_cast<LPARAM>(&app.hotkey));
    CHECK(h && GetDlgItem(h, 106) && WORD(SendDlgItemMessageW(h, 106, HKM_GETHOTKEY, 0, 0)) == code);
    DestroyWindow(h);
    CHECK(app.hotkey.change(0));
    app.motionGroup = Office;
    app.motionOpen = true;
    app.motionAt = GetTickCount64() - 32;
    frame(nullptr, 968, 845, 96, false);
    app.motionOpen = false;
    app.motionAt = GetTickCount64() - 40;
    frame(nullptr, 968, 845, 144, true);
    app.finishMotion();
    frame(nullptr, 655, 390, 96, false);
    click(Desk, Screen::GuideTab);
    CHECK(app.tab == Screen::GuideTab && app.workspace());
    frame(L"Guide.png", 892, 640, 96, false);
    click(DismissGuide);
    CHECK(!app.firstUse && app.overview());
    frame(nullptr, 900, 720, 96, false);
    auto beforePreview = app.model.journal.records.size();
    click(PreviewMinimal);
    CHECK(app.workspace() && app.tab == Screen::ProfilesTab && app.profiles.mode == 2);
    CHECK(app.profiles.changes && app.model.journal.records.size() == beforePreview);
    app.act({OpenGroup, Screen::home});
    frame(nullptr, 900, 720, 96, false);
    click(Desk);
    CHECK(app.workspace() && app.tab == Screen::ProfilesTab);
    frame(nullptr, 900, 720, 96, false);
    click(ProfileMode, 3);
    CHECK(app.profiles.mode == 3 && !app.profiles.changes);
    CHECK(app.profiles.pick(1, 1, true) && app.profiles.changes == 1);
    app.act({ProfileMode, 0});
    CHECK(app.profiles.plan[1].choice != 1);
    app.act({ProfileMode, 3});
    CHECK(app.profiles.plan[1].choice == 1 && app.profiles.changes == 1);
    frame(nullptr, 655, 390, 144, true);
    frame(L"Custom.png", 960, 706, 96, false);
    CHECK(app.profiles.pick(1, -1, true) && !app.profiles.changes);
    click(ProfileMode, 1);
    auto& p = app.profiles;
    auto& m = app.model;
    CHECK(p.changes > 0 && !p.plan.back().eligible && p.plan.size() == 16);
    CHECK(!p.pick(15, 0, true));
    CHECK(!p.plan[14].eligible);
    CHECK(!p.plan[1].changes());
    CHECK(p.pick(1, 1, true));
    CHECK(p.plan[1].changes());
    app.act({ProfileMode, 0});
    CHECK(!p.plan[1].changes());
    app.act({ProfileMode, 1});
    CHECK(p.plan[1].choice == 1);
    app.notify(L"");
    frame(L"StartupTray-Profiles.png", 930, 753, 120, false);
    auto original = m.db.entries;
    int n = p.changes;
    click(ApplyProfile);
    CHECK(int(p.snapshot.records.size()) == n && p.changes == 0 && m.db.entries[1].state.enabled());
    CHECK(int(m.journal.records.size()) == n);
    frame(nullptr, 930, 753, 120, true);
    click(UndoProfile);
    CHECK(p.snapshot.records.empty());
    for (size_t i = 0; i < original.size(); ++i)
        CHECK(m.db.entries[i].state == original[i].state);
    int done = 0, skip = 0;
    m.db.entries[1].cmd += L" -changed";
    CHECK(p.run(nullptr, m, done) == ERROR_REVISION_MISMATCH && done == 0);
    m.db.entries = original;
    CHECK(!p.run(nullptr, m, done) && done == n);
    m.db.entries[1].cmd += L" -changed";
    CHECK(!p.undo(nullptr, m, done, skip) && skip == 1 && done == n - 1);
    CHECK(m.db.entries[1].state.enabled() && !p.snapshot.records.empty());
    m.db.entries[1].cmd = original[1].cmd;
    CHECK(!p.undo(nullptr, m, done, skip) && done == 1 && !skip);
    app.act({Desk, Screen::HealthTab});
    CHECK(app.rows.front() == 14 && app.missing == 1 && !purpose(m.db.entries[0]).empty());
    frame(L"Health.png", 925, 730, 96, false);
    click(AuditSwitch, 14);
    CHECK(!m.db.entries[14].state.enabled());
    CHECK(!m.undo(nullptr));
    Entry missing{User, L"Ghost", exePath() + L".definitely-missing.exe"};
    CHECK(healthOf(missing, false) == Health::Missing);
    missing.cmd = L"\\\\server\\share\\app.exe";
    CHECK(healthOf(missing, false) == Health::Unverified);
    missing.cmd = L"script.cmd";
    CHECK(healthOf(missing, false) == Health::Unverified);
    auto& q = app.delays;
    auto& item = m.db.entries.front();
    CHECK(q.set(nullptr, m, item, 10) == ERROR_NOT_SUPPORTED);
    CHECK(q.set(nullptr, m, m.db.entries.back(), 30) == ERROR_NOT_SUPPORTED);
    CHECK(!q.set(nullptr, m, item, 60) && !item.state.enabled());
    CHECK(q.matches(q.storage.records.front(), m.db, true));
    // Store only synthetic values in an isolated directory next to the test binary.
    {
        Str dir = L".\\toolbox-" + to_wstring(GetCurrentProcessId()) + L"-" + to_wstring(GetTickCount64());
        CHECK(CreateDirectoryW(dir.c_str(), nullptr));
        Profiles disk;
        disk.start(dir);
        disk.refresh(m, q.reserved());
        CHECK(!disk.failed && !disk.snapshot.failed && disk.plan[1].eligible);
        CHECK(disk.pick(1, 1, false));
        CHECK(disk.snapshot.persist(q.storage.records));
        Profiles loaded;
        loaded.start(dir);
        loaded.refresh(m, q.reserved());
        CHECK(!loaded.failed && !loaded.snapshot.failed && loaded.plan[1].choice == 1);
        CHECK(loaded.snapshot.records.size() == 1);
        CHECK(loaded.snapshot.records[0].status(m.db) == Recovery::Ready);
        Delays pending;
        CHECK(pending.storage.start(dir + L"\\delays-v1.dat"));
        CHECK(pending.storage.persist(q.storage.records));
        Delays rebooted;
        CHECK(rebooted.storage.start(pending.storage.path));
        CHECK(rebooted.storage.records.size() == 1 &&
              rebooted.matches(rebooted.storage.records[0], m.db, true));
        CHECK(rebooted.storage.persist({}));
        CHECK(!pending.storage.persist(q.storage.records));
        CHECK(loaded.pick(1, 0, false));
        CHECK(!disk.pick(1, 0, false));
        for (auto& file : {disk.choices.path, disk.snapshot.path, pending.storage.path})
            CHECK(DeleteFileW(file.c_str()));
        CHECK(RemoveDirectoryW(dir.c_str()));
    }
    q.arm(100);
    CHECK(q.take(60099).empty() && q.take(60100).size() == 1 && q.take(60500).empty());
    CHECK(!q.set(nullptr, m, item, 120) && waitSeconds(*q.get(item.id())) == 120);
    item.cmd += L" -conflict";
    CHECK(!q.matches(q.storage.records.front(), m.db, true));
    CHECK(q.cancel(nullptr, m, item.id(), true) == ERROR_REVISION_MISMATCH);
    item.cmd = original[0].cmd;
    app.act({Desk, Screen::DelayTab});
    CHECK(app.delayActive[0]);
    frame(L"Delay.png", 925, 730, 96, false);
    app.act({Desk, 0});
    CHECK(!p.plan[0].eligible);
    CHECK(!q.cancel(nullptr, m, item.id(), true) && item.state.enabled());
    CHECK(q.storage.records.empty());
    app.unread.insert(item.id());
    app.act({ReviewNew});
    frame(nullptr, 860, 640, 120, false);
    click(ReviewAllow, 0);
    CHECK(app.unread.empty() && item.state.enabled());
    app.unread.insert(item.id());
    app.act({ReviewNew});
    frame(nullptr, 860, 640, 120, false);
    click(ReviewBlock, 0);
    CHECK(app.unread.empty() && !item.state.enabled());
    CHECK(!m.undo(nullptr));
    // Simulate a week of activity for the chart without touching the clock or system startup.
    FILETIME now;
    GetSystemTimeAsFileTime(&now);
    ULARGE_INTEGER raw{};
    raw.HighPart = now.dwHighDateTime;
    raw.LowPart = now.dwLowDateTime;
    for (size_t i = 0; i < m.journal.records.size(); ++i) {
        ULARGE_INTEGER earlier{};
        earlier.QuadPart = raw.QuadPart - (i * i % 11) * 864000000000ULL;
        m.journal.records[i].time = {earlier.LowPart, earlier.HighPart};
    }
    app.act({Desk, Screen::TrendTab});
    CHECK(app.trend.days == 7 && app.trend.total.count() > 0);
    frame(L"StartupTray-Trends.png", 915, 610, 120, true);
    click(Period, 30);
    CHECK(app.trend.total.count() == int(m.journal.records.size()));
    m.journal.records[0].pending = true;
    app.updateRows();
    CHECK(app.trend.total.count() == int(m.journal.records.size() - 1));
    for (bool en : {false, true}) {
        useEnglish = en;
        for (int tab = 0; tab < 6; tab++) {
            app.act({Desk, tab});
            frame(nullptr, 655, 390, 144, en);
            app.roll(app.maxOffset());
            frame(nullptr, 655, 390, 192, !en);
            if (en && tab == 0) {
                app.roll(0);
                frame(L"Profiles-English.png", 930, 730, 96, true);
            }
        }
    }
    useEnglish = false;
    app.key(VK_ESCAPE, false, false);
    CHECK(app.overview());
    app.key('T', true, false);
    CHECK(app.workspace());
    app.key('F', true, false);
    CHECK(app.overview());
    puts("PASS toolbox, profile changes and restore, conflicts, health, purpose, reminder decisions, delay "
         "queue, trends, hotkeys, onboarding and both languages.");
}
static double ticksMs() {
    LARGE_INTEGER f{}, n{};
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&n);
    return double(n.QuadPart) * 1000.0 / double(f.QuadPart);
}
static void bench() {
    for (int n : {5, 100, 500}) {
        app.model = Model{};
        app.model.demo = true;
        app.full = true;
        app.section = Screen::home;
        app.query.clear();
        app.opened.fill(false);
        for (int i = 0; i < n; i++) {
            auto name = L"Sample " + to_wstring(i);
            app.model.db.entries.push_back({User, name, L"C:\\Demo\\Steam.exe", name});
        }
        app.read(true);
        auto start = ticksMs();
        app.read(true);
        frame(nullptr, 940, 750, 96, false);
        auto manager = ticksMs() - start;
        CHECK(int(app.groups[Play].size()) == n);
        app.full = false;
        vector<double> elapsed;
        for (int rep = 0; rep < 16; rep++) {
            auto begin = ticksMs();
            app.read(true);
            frame(nullptr, 380, 345, 96, false);
            elapsed.push_back(ticksMs() - begin);
        }
        std::sort(elapsed.begin(), elapsed.end());
        CHECK(app.rows.size() == 4);
        printf("BENCH simulated %d apps. Dashboard %.2f ms. Quick panel median %.2f ms, max %.2f ms.\n", n,
               manager, (elapsed[7] + elapsed[8]) / 2, elapsed.back());
    }
}
static ULONGLONG cpuTime() {
    FILETIME a, b, k, u;
    CHECK(GetProcessTimes(GetCurrentProcess(), &a, &b, &k, &u));
    auto number = [](FILETIME t) {
        ULARGE_INTEGER n{};
        n.HighPart = t.dwHighDateTime;
        n.LowPart = t.dwLowDateTime;
        return n.QuadPart;
    };
    return number(k) + number(u);
}
static void footprint(const char* tag) {
    PROCESS_MEMORY_COUNTERS_EX m{};
    m.cb = sizeof(m);
    CHECK(GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&m, sizeof(m)));
    SYSTEM_INFO system{};
    GetSystemInfo(&system);
    vector<ULONG_PTR> table(32768);
    auto rows = reinterpret_cast<PSAPI_WORKING_SET_INFORMATION*>(table.data());
    double unique = -1;
    if (QueryWorkingSet(GetCurrentProcess(), rows, DWORD(table.size() * sizeof(ULONG_PTR)))) {
        unique = 0;
        for (ULONG_PTR i = 0; i < rows->NumberOfEntries; i++)
            if (!rows->WorkingSetInfo[i].Shared)
                unique += system.dwPageSize;
    }
    printf("BENCH %s working set %.2f MiB, private working set %.2f MiB, private commit %.2f MiB.\n", tag,
           m.WorkingSetSize / 1048576., unique / 1048576., m.PrivateUsage / 1048576.);
}
static void liveBenchmark() {
    const auto beforeProbe = ticksMs();
    const auto isolated = FolderProbe::load();
    const auto shellTime = ticksMs() - beforeProbe;
    // Separate read-only process. No RegisterHotKey, no tray icon, no test changes.
    CHECK(createUI(GetModuleHandleW(nullptr), true));
    CHECK(!app.quick && !app.details && !app.edit && !panelToken);
    // Never repair or move a user's files from the benchmark.
    SavedNames settings;
    settings.start(L"settings-v1.dat");
    Preferences prefs;
    if (PreferenceFile::parse(settings, prefs))
        app.preferences.value = prefs;
    app.loadAlerts();
    app.model.pins.start();
    app.model.pinError = !app.model.pins.load();
    app.model.journal.start();
    app.model.assignments.start(L"categories.dat");
    app.model.categoryError = !app.model.assignments.load();
    auto base = known(FOLDERID_LocalAppData);
    if (!base.empty()) {
        auto dir = base + L"\\StartupTray";
        app.profiles.start(dir);
        app.timeline.start(dir, false);
        // Benchmark may read real data but must never write the normal timeline.
        app.timeline.archive.memory = true;
        app.timeline.backup.memory = true;
        app.delays.storage.start(dir + L"\\delays-v1.dat");
        app.welcome.start(L"intro-v1.dat");
        app.welcome.load();
        app.hotkey.storage.start(L"hotkey-v1.dat");
        app.hotkey.storage.load();
    }
    if (app.reminders)
        app.watcher.start();
    app.observe(scan());
    footprint("startup");
    printf("BENCH Windows folder resolution %s %.2f ms.\n", isolated ? "isolated" : "fallback", shellTime);
    auto start = ticksMs();
    auto cpu = cpuTime();
    MSG msg{};
    while (ticksMs() - start < 5000) {
        DWORD result = MsgWaitForMultipleObjectsEx(app.watcher.count, app.watcher.events.data(),
                                                   DWORD(std::max(1., 5000 - (ticksMs() - start))),
                                                   QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        if (result < app.watcher.count)
            app.watcher.signal(result);
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    auto used = cpuTime() - cpu;
    printf("BENCH idle %.2f s, CPU time %.3f ms (%.3f percent of one core), %lu watches.\n",
           (ticksMs() - start) / 1000, used / 10000., used / 100. / (ticksMs() - start), app.watcher.count);
    vector<double> times;
    for (int i = 0; i < 21; ++i) {
        auto begin = ticksMs();
        app.show(false);
        frame(nullptr, 380, app.quickHeight(), 96, false);
        times.push_back(ticksMs() - begin);
        if (!i)
            CHECK(app.rows.empty() || app.cache.defer);
        if (app.cache.defer) {
            // Time complete reopens even if a file has changed or cannot be cached.
            auto pins = app.rows;
            CHECK(app.pinRead.thread && WaitForSingleObject(app.pinRead.thread, 15000) == WAIT_OBJECT_0);
            MSG load{};
            CHECK(PeekMessageW(&load, app.host, Client::pinDetailsMessage, Client::pinDetailsMessage,
                               PM_REMOVE));
            DispatchMessageW(&load);
            CHECK(!app.cache.placeholderOnly() && app.rows == pins);
            frame(nullptr, 380, app.quickHeight(), 96, false);
            if (i)
                times.back() = ticksMs() - begin;
        }
        if (!i)
            printf("BENCH first frame with full metadata and icons %.2f ms.\n", ticksMs() - begin);
    }
    double first = times.front();
    times.erase(times.begin());
    std::sort(times.begin(), times.end());
    printf("BENCH live read-only scan and offscreen first frame %.2f ms, warm median %.2f ms, P95 %.2f ms.\n",
           first, (times[9] + times[10]) / 2, times[18]);
    CHECK(app.quick && !app.details);
    app.cache.images.clear();
    footprint("after quick panel");
    CHECK(ensurePanels(true) && app.details && app.edit);
    CHECK(ensurePanels(false) && app.details && app.edit);
    app.watcher.stop();
    destroyUI();
}
