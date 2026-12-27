#pragma once
static void settingsTests() {
    // Real settings codec and UI, with paths belonging only to this test.
    const Str root = L".\\ui-" + to_wstring(GetCurrentProcessId()) + L"-" + to_wstring(GetTickCount64());
    CHECK(CreateDirectoryW(root.c_str(), nullptr));
    const Str file = root + L"\\settings.dat", alerts = root + L"\\alerts.dat";
    CHECK(app.model.demo && !app.preview() && app.preferences.load(file) && app.loadAlerts(alerts));
    auto& prefs = app.preferences;
    CHECK(!prefs.value.openManager && prefs.value.language == 0 && prefs.value.appearance == 0);
    CHECK(prefs.value.english() == systemEnglish());
    CHECK(prefs.value.night(true) && !prefs.value.night(false));
    CHECK(app.reminders && app.overview());
    CHECK(!prefs.save({-1, 1, false}) && !prefs.save({1, 4, true}));
    auto list = app.model.pins.ids;
    auto records = app.model.journal.records.size();
    auto entries = app.model.db.entries.size();
    int custom = app.model.availableGroup();
    CHECK(!app.model.nameGroup(custom, L"我的常用"));
    CHECK(!app.model.assign(app.model.db.entries[0], custom));
    CHECK(app.model.group(app.model.db.entries[0]) == custom);
    CHECK(app.model.nameGroup(custom, L"Productivity") == ERROR_ALREADY_EXISTS);
    frame(nullptr, 940, 705, 96, false);
    click(SettingsPage);
    CHECK(app.showingSettings() && app.rows.empty() && app.offset == 0);
    CHECK(!(GetWindowLongPtrW(app.edit, GWL_STYLE) & WS_VISIBLE));
    frame(nullptr, 940, 705, 96, false);
    click(SetLanguage, 1);
    CHECK(!useEnglish && prefs.value.language == 1);
    app.notify(L"");
    frame(L"StartupTray-Settings.png", 890, 633, 120, false);
    click(SetLanguage, 3);
    CHECK(useTraditional && !useEnglish && Str(tr(L"设置", L"Settings")) == L"設置");
    frame(nullptr, 655, 390, 96, false);
    click(ChooseAccent, 1);
    frame(nullptr, 655, 390, 120, false);
    click(ChooseDensity, 1);
    frame(nullptr, 655, 390, 144, false);
    click(ChooseGlass, 1);
    CHECK(app.preferences.value.glass && app.preferences.value.compact && app.preferences.value.accent == 1);
    app.notify(L"");
    frame(L"Appearance.png", 890, 750, 120, false);
    click(SetLanguage, 2);
    CHECK(!useTraditional);
    app.act({ChooseGlass, 0});
    app.act({ChooseDensity, 0});
    app.act({ChooseAccent, 0});
    CHECK(useEnglish && prefs.value.language == 2 && groupLabel(Office) == L"Productivity");
    CHECK(app.model.labelFor(custom) == L"我的常用" && app.model.group(app.model.db.entries[0]) == custom);
    CHECK(app.model.nameGroup(custom, L"办公学习") == ERROR_ALREADY_EXISTS);
    CHECK(classify(Entry{User, L"Realtek", L"RtkAudUService64.exe"}).group == System);
    CHECK(classify(Entry{User, L"微信", L"WeChat.exe"}).group == Social);
    CHECK(cardSource(User) == L"User · Reg");
    CHECK(explain(ERROR_CANCELLED).find(L"Canceled") != Str::npos);
    wchar_t title[128] = {};
    GetWindowTextW(app.details, title, 128);
    CHECK(Str(title).find(L"Startup apps") != Str::npos);
    frame(nullptr, 940, 705, 96, false);
    click(SetTheme, 2);
    CHECK(app.dark && prefs.value.night(false));
    SendMessageW(app.host, WM_THEMECHANGED, 0, 0);
    CHECK(app.dark);
    frame(nullptr, 940, 705, 120, true);
    click(SetStartPanel, 1);
    CHECK(prefs.value.openManager && app.dark);
    app.notify(L"");
    frame(L"Settings-English.png", 890, 633, 120, true);
    click(AlertSwitch);
    CHECK(!app.reminders && !app.watcher.count);
    CHECK(app.loadAlerts(alerts) && !app.reminders);
    frame(nullptr, 655, 390, 144, true);
    click(AlertSwitch);
    CHECK(app.reminders && app.loadAlerts(alerts) && app.reminders && !app.watcher.count);
    PreferenceFile restarted;
    CHECK(restarted.load(file) && restarted.value.language == 2 && restarted.value.openManager &&
          restarted.value.appearance == 2);
    CHECK(!app.preferences.failed && app.model.journal.records.size() == records &&
          app.model.db.entries.size() == entries && app.model.pins.ids == list);
    const auto before = app.model.history.size();
    app.key('Z', true, false);
    CHECK(app.model.history.size() == before);
    app.focus = {};
    app.key(VK_DOWN, false, false);
    CHECK((app.focus == Target{SetLanguage, 2}));
    app.key(VK_DOWN, false, false);
    app.key(VK_LEFT, false, false);
    CHECK((app.focus == Target{SetTheme, 1}));
    app.key(VK_SPACE, false, false);
    CHECK(!app.dark && prefs.value.appearance == 1);
    CHECK(!restarted.save({1, 2, false}) && restarted.failed);
    CHECK(restarted.load(file) && restarted.value.appearance == 1);
    app.act({SetTheme, 2});
    app.notify(L"");
    frame(L"Settings-Small.png", 655, 390, 144, true);
    click(HistoryPage);
    CHECK(app.showingHistory());
    frame(L"History-English.png", 920, 706, 96, true);
    app.key(VK_ESCAPE, false, false);
    CHECK(app.overview());
    CHECK(!app.model.deleteGroup(custom));
    app.opened.fill(false);
    app.opened[Office] = true;
    app.updateRows();
    for (const auto& e : app.model.db.entries)
        app.cache.get(e, false);
    frame(L"StartupTray-English.png", 952, 975, 96, true);
    for (auto dpi : {96, 120, 144, 168, 192}) {
        for (int lang : {1, 2, 3}) {
            app.key(VK_OEM_COMMA, true, false);
            CHECK(app.showingSettings());
            app.act({SetLanguage, lang});
            CHECK(useEnglish == (lang == 2) && useTraditional == (lang == 3));
            for (bool dark : {true, false}) {
                frame(nullptr, 655, 390, dpi, dark);
                frame(nullptr, 754, 505, dpi, dark);
            }
            app.key(VK_ESCAPE, false, false);
            frame(nullptr, 655, 390, dpi, lang == 2);
            app.key('H', true, false);
            frame(nullptr, 655, 390, dpi, lang == 1);
            app.key('F', true, false);
            CHECK(app.overview());
        }
    }
    app.show(false);
    app.notify(L"");
    frame(L"Quick-English.png", 380, 345, 120, true);
    app.key(VK_OEM_COMMA, true, false);
    CHECK(app.showingSettings());
    app.key('F', true, false);
    SetWindowTextW(app.edit, L"PowerPoint");
    CHECK(!app.query.empty());
    app.key(VK_OEM_COMMA, true, false);
    CHECK(app.query.empty() && app.showingSettings());
    app.act({SetLanguage, 1});
    CHECK(!useEnglish && cardSource(User) == L"个人 · 注册表");
    app.act({SetTheme, 0});
    app.act({SetStartPanel, 0});
    CHECK(!prefs.value.openManager && app.dark == darkMode());
    // Invalid files must never be silently overwritten with defaults.
    SavedNames invalid;
    invalid.path = file;
    CHECK(invalid.save({L"L|1", L"T|9", L"P|1"}));
    CHECK(!restarted.load(file) && restarted.failed && !restarted.save({0, 1, false}));
    SavedNames verify;
    verify.path = file;
    CHECK(verify.load() && verify.ids == invalid.ids);
    CHECK(invalid.save({L"L|2", L"L|1", L"P|0"}));
    CHECK(!restarted.load(file));
    SavedNames external;
    external.path = alerts;
    CHECK(external.save({L"0|off"}));
    app.act({AlertSwitch});
    CHECK(app.alertError && app.reminders);
    CHECK(app.loadAlerts(alerts) && !app.reminders);
    CHECK(!app.loadAlerts(file) && app.alertError && !app.reminders);
    CHECK(DeleteFileW(file.c_str()) && DeleteFileW(alerts.c_str()) && RemoveDirectoryW(root.c_str()));
    app.alertError = false;
    app.preferences = {};
    app.alertPreference = {};
    app.act({OpenGroup, Screen::home});
    puts("PASS settings, native UI, persistence, corrupt and stale files, alerts, keyboard, zh/en, "
         "100/125/150/175/200 percent scaling.");
}
static void sampleSessionTests() {
    sampleApps(app.model);
    app.reminders = false;
    app.opened.fill(false);
    app.opened[Office] = true;
    app.localize();
    app.read(true);
    CHECK(app.preview() && app.model.db.entries.size() == 16 && app.model.pins.ids.size() == 4);
    frame(L"Demo.png", 940, 760, 96, false);
    for (auto& r : app.regions)
        CHECK(r.t.act != Choose);
    const auto n = app.model.db.entries.size();
    app.act({Choose}, exePath());
    CHECK(app.model.db.entries.size() == n);
    const bool on = app.model.db.entries[0].state.enabled();
    click(Modify, 0);
    CHECK(app.model.db.entries[0].state.enabled() != on && app.model.journal.records.size() == 1);
    app.act({HistoryPage});
    frame(nullptr, 940, 700, 96, false);
    click(RestoreItem, 0);
    CHECK(app.model.db.entries[0].state.enabled() == on && app.model.journal.records.size() == 2);
    app.act({SettingsPage});
    app.act({SetLanguage, 2});
    app.act({SetStartPanel, 1});
    app.act({AlertSwitch});
    CHECK(app.reminders && app.model.demo && useEnglish && app.preferences.value.openManager);
    CHECK(!app.watcher.count && app.preferences.storage.path.empty() && app.model.journal.path.empty() &&
          app.alertPreference.path.empty());
    CHECK(app.model.pins.path.empty() && app.model.assignments.path.empty());
    CHECK(!app.model.db.entries.back().writable());
    app.act({SetLanguage, 1});
    puts("PASS isolated demo switch, restore, settings, alerts, locked item, disabled Add and in-memory "
         "state.");
}
