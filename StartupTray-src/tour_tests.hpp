#pragma once
static void tourTests() {
    sampleApps(app.model);
    app.firstUse = true;
    app.full = true;
    app.section = Screen::home;
    app.preferences = {};
    app.timeline = {};
    app.profiles = Profiles{};
    app.delays = Delays{};
    app.unread.clear();
    app.initDesk(false);
    app.simple = false;
    app.opened.fill(false);
    app.opened[Office] = true;
    app.notify(L"");
    useEnglish = useTraditional = false;
    app.show(true);
    CHECK(app.touring() && app.tourStep == 0);
    CHECK(!(GetWindowLongPtrW(app.edit, GWL_STYLE) & WS_VISIBLE));
    auto initial = app.model.db.entries;
    auto pins = app.model.pins.ids;
    auto folded = app.opened;
    auto verify = [&]() {
        const Box a = app.spotlight, b = app.tipBox;
        CHECK(a.w > 0 && a.h > 0 && b.w > 0 && b.h > 0);
        CHECK(a.x + a.w <= b.x || b.x + b.w <= a.x || a.y + a.h <= b.y || b.y + b.h <= a.y);
        CHECK(b.x >= -app.rail && b.x + b.w <= app.width && b.y >= 0 && b.y + b.h <= app.height);
        CHECK(app.hit(a.x + a.w / 2, a.y + a.h / 2).act == TourSpot);
        for (const auto& r : app.regions)
            CHECK(r.t.act == TourSkip || r.t.act == TourSpot || r.t.act == TourNext || r.t.act == TourBack);
    };
    frame(L"Tour.png", 1100, 784, 120, false);
    verify();
    auto c = app.card(0);
    CHECK(app.spotlight.contains(c.x + c.w - 34, c.y + c.h - 22));
    app.act({Modify, 0});
    app.act({PinIt, 0});
    app.key('Z', true, false);
    app.key('F', true, false);
    SendMessageW(app.details, WM_MOUSEWHEEL, MAKEWPARAM(0, -WHEEL_DELTA), 0);
    CHECK(!app.offset && app.tourStep == 0);
    click(TourSpot);
    CHECK(app.tourStep == 1);
    frame(L"Tour-pin.png", 1100, 784, 120, true);
    verify();
    CHECK(app.spotlight.contains(c.x + c.w - 22, c.y + 21));
    click(TourBack);
    CHECK(app.tourStep == 0);
    for (int i = 0; i < Screen::tourCount; ++i) {
        CHECK(app.tourStep == i);
        for (int w : {655, 800, 844, 900, 1100}) {
            useEnglish = w == 800;
            useTraditional = w == 844;
            app.simple = w == 900;
            frame(i == 2 && w == 655 ? L"Tour-small.png" : nullptr, w,
                  w == 655   ? 390
                  : w == 844 ? 500
                  : w == 900 ? 617
                             : 750,
                  w == 655   ? 144
                  : w == 844 ? 192
                  : w == 900 ? 168
                  : w == 800 ? 120
                             : 96,
                  w == 900);
            verify();
        }
        click(TourNext);
    }
    CHECK(!app.touring() && !app.firstUse && !app.welcome.configured);
    CHECK(GetWindowLongPtrW(app.edit, GWL_STYLE) & WS_VISIBLE);
    CHECK(pins == app.model.pins.ids && app.opened == folded && app.model.history.empty());
    for (int i = 0; i < int(initial.size()); i++)
        CHECK(app.model.db.entries[i].state == initial[i].state);
    app.show(true);
    CHECK(!app.touring());
    app.act({Desk, Screen::GuideTab});
    frame(nullptr, 655, 390, 96, false);
    click(StartTour);
    CHECK(app.touring());
    app.key(VK_RIGHT, false, false);
    CHECK(app.tourStep == 1);
    app.key(VK_LEFT, false, false);
    CHECK(app.tourStep == 0);
    app.key(VK_ESCAPE, false, false);
    CHECK(!app.touring());
    app.key(VK_F1, false, false);
    CHECK(app.touring());
    app.key(VK_TAB, false, false);
    app.key(VK_TAB, false, false);
    app.key(VK_RETURN, false, false);
    CHECK(!app.touring());
    app.firstUse = true;
    app.show(false);
    frame(nullptr, 382, 345, 96, false);
    CHECK(!app.touring() && app.firstUse);
    click(Manage);
    CHECK(app.touring());
    frame(nullptr, 1100, 784, 96, false);
    click(TourSkip);
    CHECK(!app.touring() && !app.firstUse);
    app.show(true);
    CHECK(!app.touring());
    app.model = Model{};
    app.model.demo = true;
    app.read(true);
    app.key(VK_F1, false, false);
    for (int i = 0; i < Screen::tourCount; i++) {
        frame(nullptr, 655, 390, 96, false);
        verify();
        app.key(VK_RETURN, false, false);
    }
    CHECK(!app.touring());
    // Exercise only the completion marker, with a private test path instead of the user's folder.
    wchar_t cwd[32768]{};
    CHECK(GetCurrentDirectoryW(32768, cwd) > 0);
    const Str marker = Str(cwd) + L"\\tour-fixture-" + to_wstring(GetCurrentProcessId()) + L"-" +
                       to_wstring(GetTickCount64()) + L".dat";
    CHECK(GetFileAttributesW(marker.c_str()) == INVALID_FILE_ATTRIBUTES);
    const auto originalWelcome = app.welcome;
    app.welcome = {};
    app.welcome.path = marker;
    app.model.demo = false;
    app.firstUse = app.welcome.load() && !app.welcome.configured;
    CHECK(app.firstUse);
    app.endTour(false);
    CHECK(app.firstUse && GetFileAttributesW(marker.c_str()) == INVALID_FILE_ATTRIBUTES);
    app.endTour(true);
    SavedNames nextSession;
    nextSession.path = marker;
    CHECK(nextSession.load() && nextSession.configured && nextSession.ids == vector<Str>{L"g|done"});
    CHECK(!app.firstUse && DeleteFileW(marker.c_str()));
    app.welcome = originalWelcome;
    app.model.demo = true;
    puts("PASS first launch, spotlight placement, input isolation, replay, empty list, quick panel, skip and "
         "completion.");
}
