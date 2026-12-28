#pragma once

static void quickCacheTests() {
    auto draw = [](bool dark = false, int dpi = 96) { frame(nullptr, 380, 345, dpi, dark); };
    app.snapshot.clear();
    frame(L"QuickFresh.png", 380, 345, 96, false);
    CHECK(app.snapshot.image && !app.regions.empty());
    auto hits = app.snapshot.reuses;
    frame(L"QuickCached.png", 380, 345, 96, false);
    CHECK(app.snapshot.reuses == hits + 1);
    Bytes a, b;
    CHECK(bytesFromFile(L"QuickFresh.png", a, 2 * 1024 * 1024));
    CHECK(bytesFromFile(L"QuickCached.png", b, 2 * 1024 * 1024) && a == b);
    auto& e = app.model.db.entries[app.rows.front()];
    auto saved = e.state;
    e.state = e.state.flip();
    draw();
    CHECK(app.snapshot.reuses == hits + 1);
    e.state = saved;
    draw();
    draw(true);
    draw(true, 144);
    CHECK(app.snapshot.reuses == hits + 1);
    draw(true, 144);
    CHECK(app.snapshot.reuses == hits + 2);
    auto before = app.firstUse;
    app.firstUse = !before;
    draw(true, 144);
    app.firstUse = before;
    CHECK(app.snapshot.reuses == hits + 2);
    app.hover = {Info, app.rows.front()};
    draw(true, 144);
    CHECK(app.snapshot.reuses == hits + 2);
    app.hover = {};
    draw();
    auto hasUndo = [] {
        return std::any_of(app.regions.begin(), app.regions.end(),
                           [](const auto& r) { return r.t.act == Undo; });
    };
    CHECK(!hasUndo());
    app.model.history.emplace_back();
    draw();
    CHECK(hasUndo());
    draw();
    CHECK(hasUndo() && app.snapshot.reuses == hits + 3);
    app.model.history.pop_back();
    draw();
    CHECK(!hasUndo());
    app.hide();
    CHECK(app.cache.images.size() <= 8);
    app.model.identityCache.files[L"example.exe"] = {};
    app.model.identityCache.links[L"example.lnk"] = {};
    const auto savedPins = app.model.pins.ids;
    SendMessageW(app.host, WM_TIMER, Screen::expireQuick, 0);
    CHECK(!app.snapshot.image && app.cache.images.empty());
    CHECK(app.model.identityCache.files.empty() && app.model.identityCache.links.empty());
    CHECK(app.model.pins.ids == savedPins);
    app.show(false);
    draw();
    app.act({Refresh});
    CHECK(!app.snapshot.image && app.cache.images.empty());
    app.notify(L"");
    draw();
    puts("PASS quick frame reuse, live state, theme/DPI, tour prompt, hover, hit targets, expiry and "
         "refresh.");
}

static void backgroundReadTests() {
    Model sample;
    sample.db.entries.push_back({User, L"Probe", L"\"" + exePath() + L"\"", L"Probe"});
    sample.pins.initial(sample.db);
    auto read = [&](bool replace) {
        Client::PinRead job;
        job.start(app.host, sample);
        CHECK(job.thread);
        if (replace)
            sample.db.entries.front().cmd = L"changed.exe";
        CHECK(WaitForSingleObject(job.thread, 15000) == WAIT_OBJECT_0);
        MSG msg{};
        CHECK(PeekMessageW(&msg, app.host, Client::pinDetailsMessage, Client::pinDetailsMessage, PM_REMOVE));
        job.finish(&sample);
        CHECK(!job.thread);
    };
    read(true);
    CHECK(sample.db.entries.front().identity.target.empty());
    sample.db.entries.front().cmd = L"\"" + exePath() + L"\"";
    read(false);
    CHECK(sample.db.entries.front().identity.product == L"StartupTray");
    puts("PASS background metadata read, changed-source rejection and controlled completion.");
}

static void iconCacheTests() {
    IconCache cache;
    Entry e{User, L"Test", exePath(), L"Test"};
    e.identity.target = exePath();
    auto icon = cache.get(e, false).icon;
    auto serial = cache.get(e, false).serial;
    CHECK(icon && serial);
    ++cache.scan;
    CHECK(cache.get(e, false).icon == icon && cache.get(e, false).serial == serial);
    ++cache.scan;
    e.identity.target += L".missing";
    CHECK(!cache.get(e, false).icon && cache.get(e, false).serial != serial);
    for (int i = 0; i < 100; ++i) {
        e.name = to_wstring(i);
        cache.get(e, true);
    }
    CHECK(cache.images.size() == 64);
    cache.trim(8);
    CHECK(cache.images.size() == 8 && cache.images.count(e.id()));
    puts("PASS real icon reuse, changed target, bounded icon ownership and trim.");
}

static void crashLogTests(const Str& dir) {
    Str name = dir + L"\\crash-test.log";
    CHECK(CrashLog::path.empty());
    CrashLog::path = name;
    EXCEPTION_RECORD exception{};
    exception.ExceptionCode = 0xC0000005;
    EXCEPTION_POINTERS sample{&exception, nullptr};
    CHECK(CrashLog::handle(&sample) == EXCEPTION_CONTINUE_SEARCH);
    CrashLog::path.clear();
    Bytes content;
    CHECK(bytesFromFile(name, content, CrashLog::limit));
    std::string line(content.begin(), content.end());
    CHECK(line.find("StartupTray crash log v1\r\n") == 0);
    CHECK(line.find("Z 0.9.13.2 SEH 0xC0000005\r\n") != std::string::npos);
    CHECK(line.find('\\') == std::string::npos && line.find(".exe") == std::string::npos);
    auto file = CreateFileW(name.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    CHECK(file != INVALID_HANDLE_VALUE);
    CHECK(SetFilePointer(file, CrashLog::limit, nullptr, FILE_BEGIN) == CrashLog::limit &&
          SetEndOfFile(file));
    CloseHandle(file);
    CHECK(CrashLog::record(name.c_str(), 0x80000003));
    CHECK(bytesFromFile(name, content, CrashLog::limit) && content.size() == line.size());
    CHECK(std::string(content.begin(), content.end()).find("0x80000003") != std::string::npos);
    CHECK(DeleteFileW(name.c_str()));
    file = CreateFileW(name.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, 0, nullptr);
    DWORD n = 0;
    CHECK(file != INVALID_HANDLE_VALUE && WriteFile(file, "other", 5, &n, nullptr) && n == 5);
    CloseHandle(file);
    CHECK(!CrashLog::record(name.c_str(), 42));
    CHECK(bytesFromFile(name, content, CrashLog::limit) &&
          std::string(content.begin(), content.end()) == "other");
    CHECK(DeleteFileW(name.c_str()));
    puts("PASS synthetic exception, minimal private log, rotation, unrelated-file protection and OS "
         "fallback.");
}
