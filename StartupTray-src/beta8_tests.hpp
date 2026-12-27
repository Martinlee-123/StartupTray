#pragma once
static void updateTests() {
    Version current = Version::parse("v0.9.10-beta.8");
    CHECK(current.valid() && current.label() == L"0.9.10 Beta 8");
    CHECK(current.parts > Version::parse("v0.9.9").parts);
    CHECK(current.parts < Version::parse("v0.9.10").parts);
    CHECK(current.parts < Version::parse("0.9.10-beta.10\n").parts);
    for (auto tag : {"", "v", "v-1.0.0", "v1.0", "1.0.65536", "v0.9.10-beta.0", "v1.2.3-beta.01",
                     "0.9.10.exe", "v2.0.0\nhttps://example.org", "v9.9.9/abc"})
        CHECK(!Version::parse(tag).valid());
    UpdateCheck::Result r;
    r.compare(404, "", 200, "v0.9.10-beta.8\n");
    CHECK(r.complete && r.latest.parts == current.parts && !r.stablePage);
    r.compare(200, R"({"nested":{"tag_name":"v9.9.9"},"tag_name": "v1.0.0"})", 200, "v0.9.10-beta.8");
    CHECK(r.complete && r.stablePage && r.latest.label() == L"1.0.0");
    r.compare(200, R"({"tag_name":"v0.9.9"})", 200, "v0.9.10-beta.9");
    CHECK(r.complete && !r.stablePage && r.latest.label() == L"0.9.10 Beta 9");
    r.compare(403, "", 200, "v0.9.10-beta.8");
    CHECK(!r.complete && r.latest.parts == current.parts);
    r.compare(200, R"({"tag_name": "https://example.invalid/evil"})", 500, "");
    CHECK(!r.latest.valid() && !r.complete);
    const auto rc = Version::parse("v0.9.12-rc.1");
    CHECK(rc.valid() && rc.label() == L"0.9.12 RC 1");
    CHECK(Version::parse("v0.9.12-beta.65535").parts < rc.parts);
    CHECK(rc.parts < Version::parse("v0.9.12-rc.2").parts);
    CHECK(Version::parse("v0.9.12-rc.65535").parts < Version::parse("v0.9.12").parts);
    CHECK(!Version::release(R"({"tag_name":"v0.9.12-rc.2"})").valid());
    for (auto tag : {"v0.9.12-rc.0", "v0.9.12-rc.01", "v0.9.12-rc.65536", "v0.9.12-rc.", "v0.9.12-rc.3/other",
                     "v0.9.12-rc.4\nBAD"})
        CHECK(!Version::parse(tag).valid());
    r.compare(200, R"({"tag_name":"v0.9.12"})", 200, "v0.9.12-rc.1");
    CHECK(r.complete && r.stablePage && r.latest.label() == L"0.9.12");
    r.compare(200, R"({"tag_name":"v0.9.11"})", 200, "v0.9.12-rc.1");
    CHECK(r.complete && !r.stablePage && r.latest.parts == rc.parts);
    UpdateCheck::Http api;
    CHECK(api.Open && api.CloseHandle && api.SetTimeouts && api.Connect && api.OpenRequest && api.SetOption &&
          api.SendRequest && api.ReceiveResponse && api.QueryHeaders && api.ReadData);
    puts("PASS version ordering, GitHub release and beta metadata, missing releases, partial and offline "
         "checks.");
}
static void configTests(const Str& dir) {
    PortableConfig c;
    c.prefs = {3, 2, true, 2, true, true};
    c.simple = true;
    c.pins = {L"0|word", L"1|应用.lnk"};
    auto custom = Model::groupPrefix(BuiltinCount);
    c.groups = {L"n|" + custom + L"项目", custom + c.pins.front(), L"o|" + c.pins.back()};
    CHECK(c.valid());
    auto encoded = c.encode();
    PortableConfig decoded;
    CHECK(PortableConfig::decode(encoded, decoded));
    CHECK(decoded.encode() == encoded && decoded.prefs.language == 3 && decoded.groups == c.groups);
    for (size_t i = 0; i < encoded.size(); ++i) {
        Bytes truncated(encoded.begin(), encoded.begin() + i);
        CHECK(!PortableConfig::decode(truncated, decoded));
    }
    encoded[15] ^= 1;
    CHECK(!PortableConfig::decode(encoded, decoded) && decoded.pins == c.pins);
    auto bad = c;
    bad.pins.push_back(c.pins.front());
    CHECK(!bad.valid());
    bad = c;
    bad.groups.erase(bad.groups.begin());
    CHECK(!bad.valid());
    bad = c;
    bad.groups.push_back(L"x|attempt");
    CHECK(!bad.valid());
    auto name = dir + L"\\portable.stcfg";
    CHECK(c.save(name) && PortableConfig::load(name, decoded) && decoded.encode() == c.encode());
    CHECK(!c.save(dir + L"\\bad.exe"));
    Client test;
    auto path = [&](const wchar_t* title) { return dir + L"\\" + title; };
    test.preferences.storage.path = path(L"ui.dat");
    test.layoutMode.path = path(L"layout.dat");
    test.alertPreference.path = path(L"alerts.dat");
    test.model.pins.path = path(L"p.dat");
    test.model.assignments.path = path(L"g.dat");
    test.model.pins.ids = {L"0|existing"};
    test.model.db.entries.push_back({User, L"Word", L"private.exe --arg", L"Word"});
    auto before = test.config();
    bool en = useEnglish, trad = useTraditional;
    CHECK(test.applyConfig(c));
    CHECK(test.config().encode() == c.encode() && test.model.db.entries.front().state == Approval{});
    CHECK(test.model.group(test.model.db.entries.front()) == BuiltinCount);
    CHECK(PortableConfig::load(path(L"before-import.stcfg"), decoded) && decoded.encode() == before.encode());
    CHECK(test.applyConfig(decoded) && test.config().encode() == before.encode());
    SavedNames changed;
    changed.path = test.alertPreference.path;
    CHECK(changed.save({L"0|off"}));
    CHECK(!test.applyConfig(c) && test.config().encode() == before.encode());
    ConfigTransaction rollback;
    CHECK(rollback.stage(test.layoutMode, {L"V|simple"}) && rollback.stage(changed, {}));
    SavedNames competing;
    competing.path = changed.path;
    CHECK(competing.save({}));
    CHECK(rollback.commit() == ConfigTransaction::Unchanged);
    CHECK(test.layoutMode.unchanged() && competing.unchanged());
    if (test.editBrush)
        DeleteObject(test.editBrush);
    useEnglish = en;
    useTraditional = trad;
    for (auto file : {L"portable.stcfg", L"before-import.stcfg", L"ui.dat", L"ui.dat.last-good",
                      L"layout.dat", L"alerts.dat", L"p.dat", L"g.dat"})
        CHECK(DeleteFileW(path(file).c_str()));
    puts("PASS portable settings, backup restore, corrupt file rejection, concurrent changes and rollback.");
}
static void beta8Ui() {
    CHECK(app.preview());
    if (!app.showingSettings())
        app.act({SettingsPage});
    auto prev = app.config();
    auto state = app.model.db.entries.front().state;
    app.act({SetLanguage, 1});
    frame(L"Transfer.png", 980, 752, 96, false);
    for (auto act : {ExportConfig, ImportConfig, CheckRelease}) {
        click(act);
        CHECK(!app.updateCheck.handle);
        frame(nullptr, 655, 390, 144, true);
    }
    CHECK(!app.fileAvailable(app.model.db.entries.front()));
    CHECK(!app.fileAvailable(Entry{User, L"test", exePath(), L"test"}));
    Client safeFile;
    CHECK(safeFile.fileAvailable(Entry{User, L"test", L"\"" + exePath() + L"\"", L"test"}));
    CHECK(!safeFile.fileAvailable(Entry{User, L"test", L"network.bat", L"test"}));
    CHECK(!app.fileAction(app.model.db.entries.front(), true));
    CHECK(!app.fileAction(app.model.db.entries.front(), false));
    CHECK(!app.model.db.entries.empty());
    click(ResetConfig);
    CHECK(app.preferences.value.language == 0 && !app.simple && app.reminders && !app.watcher.count);
    CHECK(app.model.db.entries.front().state == state && app.model.pins.path.empty());
    CHECK(app.applyConfig(prev));
    app.notify(L"");
    HANDLE gate = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    CHECK(gate != nullptr);
    Client::PinRead pending;
    pending.thread = gate;
    CHECK(!pending.finish(nullptr));
    SetEvent(gate);
    CHECK(pending.finish(nullptr) && !pending.thread);
    puts("PASS settings UI, demo file/network isolation, reset, blocked worker and nonblocking completion.");
}
