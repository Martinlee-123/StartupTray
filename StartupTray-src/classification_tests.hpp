#pragma once
static void classificationTests() {
    auto& d = dictionary();
    std::printf("Built-in offline catalog: %zu product families, %zu distinct keys, %zu conflicts.\n",
                d.programs.size(), d.index.size(), d.conflicts);
    CHECK(d.conflicts == 0 && d.programs.size() >= 500);
    for (auto& p : d.programs) {
        auto r = classify(Entry{User, p.title});
        CHECK(r.group == p.group && r.title == p.title);
        CHECK(classify(Entry{Personal, p.title + L".lnk"}).group == p.group);
    }
    for (auto& [name, id] : d.index) {
        CHECK(classify(Entry{Machine, name}).group == d.programs[id].group);
        CHECK(classify(Entry{Shared, name + L".lnk"}).group == d.programs[id].group);
    }
    Entry e{User, L"Unrecognized-ID", L"test.exe", L"Sample"};
    e.identity.target = L"C:\\Apps\\Weixin.exe";
    CHECK(classify(e).group == Social);
    e.identity.target = L"C:\\Apps\\CloudMusic.exe";
    CHECK(classify(e).group == Media);
    e.identity.target = L"D:\\SteamLibrary\\steamapps\\common\\Sample\\sample.exe";
    CHECK(classify(e).group == Play);
    e.identity.target = L"D:\\NotSteamLibrary\\common\\Sample\\sample.exe";
    CHECK(classify(e).group == Unsorted);
    e.identity.target = L"C:\\Program Files\\Discord\\Update.exe";
    CHECK(classify(e).group == Social);
    e.identity.target = L"C:\\Elsewhere\\test.exe";
    e.identity.vendor = L"Realtek Semiconductor Corp.";
    CHECK(classify(e).group == System);
    e.identity.vendor = L"Microsoft Corporation";
    CHECK(classify(e).group == Unsorted);
    e.identity.description = L"Contoso Antivirus UI";
    CHECK(classify(e).group == Security);
    e.identity.description = L"";
    e.identity.product = L"Microsoft Edge";
    CHECK(classify(e).group == Browser);
    e.identity.product = L"";
    e.identity.original = L"OneDrive.exe";
    CHECK(classify(e).group == Cloud);
    e.identity.original = L"";
    e.src = Personal;
    e.name = L"My shortcut.lnk";
    e.identity.target = L"C:\\Tools\\WeMeetApp.exe";
    CHECK(classify(e).group == Social);
    e.name = L"Spotify.lnk";
    CHECK(classify(e).group == Unsorted);
    CHECK(classify(Entry{User, L"Other", L"helper.exe --app C:\\SteamLibrary\\Game.exe"}).group == Unsorted);
    CHECK(classify(Entry{User, L"Other", L"cmd.exe /c steam.exe"}).group == Unsorted);
    CHECK(classify(
              Entry{User, L"Other", L"\"C:\\Program Files\\Microsoft\\Edge\\Application\\foo.exe\" --open"})
              .group == Browser);
    CHECK(classify(Entry{User, L"Other", L"Spotify.exe"}).group == Media);
    CHECK(classify(Entry{User, L"Steam", L"cmd.exe /c hidden.cmd"}).group == Unsorted);
    CHECK(classify(Entry{User, L"Windows PowerShell", L"powershell.exe"}).group == Utility);
    CHECK(classify(Entry{User, L"Other", L"steam.exe"}).group == Play);
    Model m;
    seed(m);
    auto& entry = m.db.entries[0];
    auto id = entry.id();
    const int old[] = {Office, Assistant, Cloud, Play, Utility, System, Unsorted};
    for (int i = 0; i < 7; ++i) {
        m.assignments.ids = {to_wstring(i) + L"|" + id, L"o|" + id};
        CHECK(m.group(entry) == old[i]);
    }
    m.assignments.ids.clear();
    CHECK(m.group(entry) == Social);
    int k = m.availableGroup();
    CHECK(k == BuiltinCount && m.assign(entry, k) == ERROR_INVALID_PARAMETER);
    CHECK(m.nameGroup(k, L"   ") == ERROR_INVALID_NAME);
    CHECK(m.nameGroup(k, L"浏览器") == ERROR_ALREADY_EXISTS);
    CHECK(!m.nameGroup(k, L"  学习常用  ", &entry));
    CHECK(m.labelFor(k) == L"学习常用" && m.group(entry) == k);
    CHECK(m.visible(true, L"学习常用") == vector<int>({0}));
    CHECK(m.nameGroup(k, L"课程项目") == 0 && m.group(entry) == k);
    CHECK(!m.deleteGroup(k) && !m.validGroup(k) && m.group(entry) == Social);
    CHECK(!m.undo(nullptr) && m.group(entry) == k);
    CHECK(!m.undo(nullptr) && m.labelFor(k) == L"学习常用");
    CHECK(!m.undo(nullptr) && m.assignments.ids.empty());
    CHECK(m.deleteGroup(Office) == ERROR_INVALID_PARAMETER);
    CHECK(!m.nameGroup(Social, L"联系朋友") && m.labelFor(Social) == L"联系朋友");
    CHECK(!m.nameGroup(Social, groupLabel(Social)) && m.assignments.ids.empty());
    for (int j = BuiltinCount; j < CategoryCount; ++j) {
        CHECK(m.availableGroup() == j);
        CHECK(!m.nameGroup(j, L"My group " + to_wstring(j)));
        CHECK(!m.assign(entry, j) && m.group(entry) == j);
    }
    CHECK(m.availableGroup() == -1);
    CHECK(!m.assign(entry, -1) && m.group(entry) == Social);
    m.demo = false;
    m.assignments.path = L".\\custom-test-" + to_wstring(GetCurrentProcessId()) + L".dat";
    CHECK(GetFileAttributesW(m.assignments.path.c_str()) == INVALID_FILE_ATTRIBUTES);
    CHECK(!m.arrange(0, CategoryCount - 1, 0));
    Model loaded;
    loaded.assignments.path = m.assignments.path;
    CHECK(loaded.assignments.load() && loaded.group(entry) == CategoryCount - 1);
    CHECK(loaded.labelFor(CategoryCount - 1) == m.labelFor(CategoryCount - 1));
    CHECK(DeleteFileW(m.assignments.path.c_str()));
    std::puts("PASS all catalog names, aliases, metadata and paths, legacy IDs, manual overrides, disk round "
              "trip.");
}
static void categoryUiTests() {
    app.model = Model{};
    seed(app.model);
    app.section = Screen::home;
    app.opened.fill(false);
    app.notify(L"");
    app.read(true);
    int k = app.model.availableGroup();
    NameDialog proposed{app.model, k, nullptr, true};
    HWND h = CreateDialogParamW(app.inst, MAKEINTRESOURCEW(101), app.details, NameDialog::proc,
                                reinterpret_cast<LPARAM>(&proposed));
    CHECK(h && GetDlgItem(h, 102));
    SetDlgItemTextW(h, 102, L"游戏娱乐");
    SendMessageW(h, WM_COMMAND, IDOK, 0);
    CHECK(!app.model.validGroup(k));
    DestroyWindow(h);
    CHECK(!app.model.nameGroup(k, L"上课用"));
    app.pendingGroup = k;
    app.updateRows();
    frame(nullptr, 900, 720, 96, false);
    CHECK(app.showGroup(k));
    dragCard(app.card(0), {20, app.groupTop() + app.groupY(k), 800, 34});
    CHECK(app.model.group(app.model.db.entries[0]) == k);
    CHECK(app.model.visible(false).front() == 0);
    frame(nullptr, 900, 720, 96, false);
    click(Fold, k);
    frame(nullptr, 900, 720, 120, true);
    CHECK(app.groups[k] == vector<int>({0}));
    click(Undo);
    CHECK(app.model.group(app.model.db.entries[0]) == Social);
    CHECK(!app.showGroup(k));
    puts("PASS native rename dialog validation, empty custom target, drag, pin integrity and undo.");
}
