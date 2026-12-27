#pragma once
static void stressTest() {
    auto& m = app.model;
    sampleApps(m);
    CHECK(createUI(GetModuleHandleW(nullptr)));
    app.full = true;
    app.section = Screen::home;
    app.firstUse = false;
    animationTests();
    for (int n : {1000, 5000}) {
        m = Model{};
        m.demo = true;
        m.sampleSession = true;
        m.db.entries.reserve(n);
        for (int i = 0; i < n; ++i) {
            Str name = L"Demo " + to_wstring(i);
            m.db.entries.push_back({User, name, L"C:\\Samples\\Steam.exe", name});
        }
        app.opened.fill(false);
        app.opened[Play] = true;
        double t = ticksMs();
        app.read(true);
        frame(nullptr, 924, 736, 96, false);
        CHECK(int(app.groups[Play].size()) == n);
        double first = ticksMs() - t;
        app.roll(app.maxOffset());
        frame(nullptr, 924, 736, 96, true);
        CHECK(app.maxOffset() > 0);
        CHECK(int(m.visible(true, L"demo").size()) == n);
        Timeline line;
        line.start({}, true);
        CHECK(!line.observe(m.db, {}));
        CHECK(line.archive.data.items.size() == size_t(n));
        for (int i = 0; i < 500; i++)
            m.db.entries[i].state = Approval{}.flip();
        CHECK(line.observe(m.db, {}));
        CHECK(line.archive.data.log.size() == 250);
        CHECK(line.backup.capture(m.db));
        Bytes protectedImage;
        Snapshot readback;
        CHECK(line.backup.data.encodeData(protectedImage, true) && readback.decodeData(protectedImage, true));
        CHECK(readback.items.size() == size_t(n));
        printf("STRESS %d apps. First grouped frame %.2f ms. Full snapshot round trip. Total %.2f ms.\n", n,
               first, ticksMs() - t);
    }
    sampleApps(m);
    app.opened.fill(false);
    app.opened[Office] = true;
    app.read(true);
    const auto initial = m.db.entries;
    auto renderOne = [](int i) {
        app.full = i % 2 == 0;
        if (i % 3 == 0)
            app.motionGroup = Office;
        else
            app.motionGroup = -1;
        app.motionOpen = i % 4 == 0;
        app.motionAt = GetTickCount64() - (i % 145);
        app.read(true);
        frame(nullptr, app.full ? 880 : 380, app.full ? 740 : 340, 96 + (i % 5) * 24, (i / 2) % 2);
        app.motionAt = 0;
        app.motionGroup = -1;
    };
    for (int i = 0; i < 30; i++)
        renderOne(i);
    DWORD gdi = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
    DWORD user = GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS);
    footprint("stress warmup");
    auto t = ticksMs();
    for (int i = 0; i < 10000; ++i) {
        int idx = i % 10;
        CHECK(!m.toggle(nullptr, m.db.entries[idx]));
        if (i % 10 == 0)
            renderOne(i / 10);
        if (i % 2500 == 2499)
            footprint("stress checkpoint");
    }
    CHECK(m.history.size() == 40 && m.journal.records.size() == 100);
    for (int i = 0; i < 16; i++)
        CHECK(m.db.entries[i].state.enabled() == initial[i].state.enabled());
    DWORD gdiEnd = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
    DWORD userEnd = GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS);
    printf("STRESS 10000 switches, 1000 frames in %.2f ms. GDI %lu -> %lu. USER %lu -> %lu.\n", ticksMs() - t,
           gdi, gdiEnd, user, userEnd);
    CHECK(gdiEnd <= gdi + 2 && userEnd <= user + 2);
    destroyUI();
    puts("PASS stress with isolated samples only");
}
