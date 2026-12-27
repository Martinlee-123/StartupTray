#pragma once
static void shellTests() {
    sampleApps(app.model);
    app.full = true;
    app.tab = Screen::ProfilesTab;
    app.section = Screen::home;
    app.timeline = {};
    app.profiles = Profiles{};
    app.delays = Delays{};
    app.unread.clear();
    app.reminders = false;
    app.unread.insert(app.model.db.entries[9].id());
    app.preferences = {};
    app.simple = false;
    app.initDesk(false);
    useEnglish = useTraditional = false;
    app.opened.fill(false);
    app.opened[Office] = true;
    app.offset = 0;
    app.notify(L"");
    app.read(true);
    frame(L"Demo.png", 1100, 784, 120, false);
    CHECK(app.hasBand() && app.rail == 196 && app.width == 904 && app.firstUse);
    CHECK(app.searchBox().y < 30);
    for (int mode : {int(Model::On), int(Model::Off), int(Model::All)}) {
        frame(nullptr, 1100, 784, 144, false);
        click(ShowFiltered, mode);
        CHECK(app.section == Screen::allApps && app.model.filter == mode);
        CHECK(app.rows.size() == (mode == Model::All ? 16u : mode == Model::On ? 9u : 7u));
        frame(nullptr, 1100, 784, 144, false);
        click(OpenGroup, Screen::home);
        CHECK(app.overview() && app.rail == 196 && app.width == 904);
    }
    frame(nullptr, 900, 620, 120, false);
    click(ChooseView, 1);
    frame(L"Simple.png", 900, 620, 120, true);
    CHECK(app.simple && !app.hasBand() && !app.layoutMode.configured);
    click(ChooseView, 0);
    CHECK(!app.simple && app.hasBand());
    for (int h : {500, 549, 550, 572, 573, 615, 650, 705, 820}) {
        for (int w : {843, 844, 1059, 1060}) {
            frame(nullptr, w, h, 120, h % 2);
            CHECK(app.clientW == app.width + app.rail);
            CHECK(bool(app.rail) == (w >= 844));
            for (auto& r : app.regions)
                if (r.rect.x < 0) {
                    CHECK(r.rect.x + r.rect.w <= 0);
                    for (auto& other : app.regions)
                        if (&other != &r && other.rect.x < 0)
                            CHECK(r.rect.y + r.rect.h <= other.rect.y ||
                                  other.rect.y + other.rect.h <= r.rect.y ||
                                  r.rect.x + r.rect.w <= other.rect.x ||
                                  other.rect.x + other.rect.w <= r.rect.x);
                }
        }
    }
    frame(nullptr, 900, 620, 120, false);
    click(Desk, Screen::LogTab);
    CHECK(app.workspace() && app.tab == Screen::LogTab);
    frame(nullptr, 900, 620, 120, false);
    click(SettingsPage);
    CHECK(app.showingSettings());
    frame(nullptr, 900, 620, 120, false);
    click(OpenGroup, Screen::allApps);
    CHECK(app.section == Screen::allApps);
    frame(nullptr, 900, 620, 120, false);
    click(OpenGroup, Screen::home);
    CHECK(app.overview());
    SetWindowTextW(app.edit, L"Discord");
    CHECK(app.rows.size() == 1 && app.searchBox().y == 56 && app.rail == 176);
    frame(nullptr, 900, 620, 120, false);
    click(Clear);
    CHECK(app.overview() && app.searchBox().y == 16);
    app.firstUse = false;
    app.unread.clear();
    app.opened.fill(false);
    app.notify(L"");
    app.read(true);
    frame(L"StartupTray-Overview.png", 1100, 801, 144, false);
    frame(L"StartupTray-Dark.png", 1100, 801, 144, true);
    click(Back);
    CHECK(!app.full && app.rail == 0);
    frame(L"StartupTray-Quick.png", 382, 345, 144, false);
    click(Manage);
    CHECK(app.full);
    puts("PASS Beta 3 sidebar, counts, search relocation, mode switch, default and narrow layouts, demo "
         "isolation and quick panel.");
}