#pragma once
static void beta10Tests() {
    Model model;
    model.db.entries = {{User, L"ChatItem", L"C:\\Tools\\app.exe", L"微信"},
                        {User, L"Meeting", L"C:\\Office\\app.exe", L"腾讯会议"},
                        {User, L"MusicItem", L"C:\\Music\\app.exe", L"网易云音乐"}};
    CHECK(model.visible(true, L" Wx ") == vector<int>({0}));
    CHECK(model.visible(true, L"TXHY　office") == vector<int>({1}));
    CHECK(model.visible(true, L"wyy  music") == vector<int>({2}));
    CHECK(model.visible(true, L"会议\t Tools").empty());
    CHECK(model.visible(true, L"C:\\Office\\app.exe") == vector<int>({1}));
    CHECK(model.visible(true, L"　 ") == vector<int>({0, 1, 2}));
    CHECK(AppSearch::nameMatch(L"WeChat", L"wct"));
    CHECK(AppSearch::nameMatch(L"Power-Toys", L"powertoys"));
    CHECK(!AppSearch::nameMatch(L"Power-Toys", L"pys"));
    CHECK(!AppSearch::nameMatch(L"微信", L"xw"));
    CHECK(!pinyinInitial(L'Q') && !pinyinInitial(0x9fff));
    puts("PASS offline initials, mixed terms, paths, whitespace and bounded name search.");

    Client ui;
    ui.model.db.incomplete = (1u << User) | (1u << Shared);
    ui.model.db.denied = 1u << User;
    CHECK(ui.partial() && ui.scanSummary().find(L"3/5") != Str::npos);
    ui.model.db.incomplete = ui.model.db.denied = 0;
    CHECK(ui.scanSummary().find(L"5/5") != Str::npos);
    auto result = [&](DWORD code, const std::string& json, DWORD manifest, const std::string& tag) {
        ui.updateCheck.state = std::make_shared<UpdateCheck::Result>();
        ui.updateCheck.state->compare(code, json, manifest, tag);
        ui.updateCheck.handle = CreateEventW(nullptr, TRUE, TRUE, nullptr);
        CHECK(ui.updateCheck.handle);
        ui.updateStatus = Screen::UpdateStatus::Checking;
        ui.checkFinished();
        CHECK(!ui.updateCheck.handle && !ui.updateCheck.state);
    };
    result(404, "", 200, "v0.9.11-beta.10");
    CHECK(ui.updateStatus == Screen::UpdateStatus::Current);
    result(403, "", 200, "v0.9.11-beta.11");
    CHECK(ui.updateStatus == Screen::UpdateStatus::Newer && ui.limitedCheck && !ui.stableLink);
    ui.full = true;
    ui.section = Screen::settings;
    CHECK(ui.updateSummary().find(L"0.9.11 Beta 11") != Str::npos && !ui.updateTitle().empty());
    result(200, R"({"tag_name":"v1.0.0"})", 200, "v0.9.11-beta.10");
    CHECK(ui.updateStatus == Screen::UpdateStatus::Newer && !ui.limitedCheck && ui.stableLink);
    result(404, "", 503, "");
    CHECK(ui.updateStatus == Screen::UpdateStatus::Unknown && ui.availableVersion.empty());
    ui.updateCheck.handle = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    CHECK(ui.updateCheck.handle);
    ui.updateCheck.started = GetTickCount64() - 23000;
    ui.checkFinished();
    CHECK(ui.updateStatus == Screen::UpdateStatus::Unknown && !ui.updateCheck.handle);
    puts("PASS source counts and retained background version results, including offline and timeout.");

    Client::PinRead capped;
    for (int k = 0; k < 2; ++k) {
        capped.thread = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        CHECK(capped.thread);
        capped.discard();
    }
    CHECK(!capped.slotAvailable());
    CHECK(SetEvent(capped.retired[0]) && capped.slotAvailable() && !capped.retired[0]);
    ui.full = false;
    ui.model.db.entries = {{User, L"fixture", L"\"" + exePath() + L"\"", L"Example"}};
    ui.model.pins.ids = {ui.model.db.entries[0].id()};
    ui.cache.defer = true;
    CHECK(ui.finishPinDetails() && !ui.cache.defer && ui.cache.unavailable);
    CHECK(ui.model.db.entries[0].identity.target.empty() && ui.model.identityCache.files.empty());
    ui.pinRead.thread = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    CHECK(ui.pinRead.thread);
    ui.pinRead.started = GetTickCount64() - 6100;
    ui.cache.defer = true;
    CHECK(ui.finishPinDetails() && !ui.cache.defer && ui.cache.unavailable && !ui.pinRead.thread);
    CHECK(!ui.cache.get(ui.model.db.entries[0], false).icon && ui.cache.images.empty());
    CHECK(ui.model.db.entries[0].identity.target.empty());
    ui.act({Modify, 0});
    CHECK(ui.model.history.empty() && ui.cache.unavailable && ui.fail);
    ui.cache.defer = true;
    ui.pinRead.thread = CreateEventW(nullptr, TRUE, TRUE, nullptr);
    ui.pinRead.state = std::make_shared<Client::PinRead::Job>();
    ui.pinRead.state->ok = true;
    ui.pinRead.state->pins = ui.model.db;
    ui.pinRead.state->pins.entries[0].identity.target = L"old.exe";
    ui.model.db.entries.front().cmd = L"new.exe";
    CHECK(ui.finishPinDetails() && !ui.cache.placeholderOnly());
    CHECK(ui.model.db.entries.front().identity.target.empty());
    puts("PASS no-worker, timeout, nonblocking retry guard, stale result and placeholder rendering.");
}
