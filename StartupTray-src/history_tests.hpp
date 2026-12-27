#pragma once
static void historyCodecTests() {
    Entry security{User, L"SecurityHealth", L"agent.exe", L"Security"};
    CHECK(!security.writable());
    security.name = L"My Shortcut.lnk";
    security.identity.target = L"C:\\Windows\\System32\\ctfmon.exe";
    CHECK(!security.writable());
    for (const auto* core : {L"lsass.exe", L"smartscreen.exe", L"Winlogon.exe", L"MSASCuiL.exe",
                             L"MsSense.exe", L"Userinit.exe"}) {
        auto e = Entry{User, L"Renamed startup item", core};
        CHECK(!e.writable() && validChange(&e, e, Approval{}.flip()) == ERROR_NOT_SUPPORTED);
    }
    Entry av{User, L"sysdiag", L"hipstray.exe", L"Test"};
    CHECK(sensitiveSwitch(av, av.state.flip()));
    Model demo;
    demo.demo = true;
    CHECK(demo.assign(av, Media) == 0 && demo.group(av) == Media);
    CHECK(sensitiveSwitch(av, av.state.flip()));
    Entry audio{User, L"RtkAudUService", L"RtkAudUService64.exe"};
    CHECK(sensitiveSwitch(audio, audio.state.flip()));
    Entry script{Personal, L"startup.cmd", L"startup.cmd", L"Sample", L"", Approval{}.flip()};
    CHECK(sensitiveSwitch(script, script.state.flip()));
    Entry ordinary{User, L"Steam", L"C:\\Games\\Steam.exe --private-test-argument", L"Steam"};
    CHECK(!sensitiveSwitch(ordinary, ordinary.state.flip()));
    auto temp = L".\\test-recovery-" + to_wstring(GetCurrentProcessId()) + L".dat";
    CHECK(GetFileAttributesW(temp.c_str()) == INVALID_FILE_ATTRIBUTES);
    HistoryStore j;
    CHECK(j.start(temp) && j.records.empty());
    const auto dest = ordinary.state.flip();
    CHECK(!j.begin(ChangeKind::Switch, ordinary, dest, L"Steam"));
    HistoryStore interrupted;
    CHECK(interrupted.start(temp) && interrupted.records.size() == 1 && interrupted.records[0].pending);
    Inventory inventory;
    inventory.entries.push_back(ordinary);
    CHECK(interrupted.records[0].status(inventory) == Recovery::Already);
    inventory.entries[0].state = dest;
    CHECK(interrupted.records[0].status(inventory) == Recovery::Ready);
    Bytes clear;
    CHECK(HistoryStore::protect(interrupted.image, clear, false));
    const Str canary = L"--private-test-argument";
    auto b = reinterpret_cast<const BYTE*>(canary.data());
    CHECK(std::search(clear.begin(), clear.end(), b, b + canary.size() * 2) == clear.end());
    CHECK(j.finish(ERROR_CANCELLED) == ERROR_CANCELLED && j.records.empty());
    CHECK(interrupted.finish(0) == historyIncomplete);
    CHECK(!j.begin(ChangeKind::Switch, ordinary, dest, L"Steam") && !j.finish(0));
    HistoryStore reloaded;
    CHECK(reloaded.start(temp) && reloaded.records.size() == 1 && !reloaded.records.front().pending);
    const auto item = reloaded.records.front();
    CHECK(item.before == Approval{} && item.after == dest);
    inventory.entries[0].cmd += L" /new";
    CHECK(item.status(inventory) == Recovery::Changed);
    inventory.entries[0].cmd = ordinary.cmd;
    inventory.entries[0].state.bytes[7] ^= 1;
    CHECK(item.status(inventory) == Recovery::Changed);
    inventory.entries[0].src = Machine;
    CHECK(item.status(inventory) == Recovery::Missing);
    Bytes invalid = reloaded.image;
    invalid.resize(invalid.size() / 2);
    vector<Record> rejected;
    CHECK(!HistoryStore::unpack(invalid, rejected) && rejected.empty());
    vector<Record> capacity(HistoryStore::limit, item);
    CHECK(j.persist(capacity));
    CHECK(!j.begin(ChangeKind::Switch, ordinary, dest, L"Later") && !j.finish(0));
    CHECK(j.records.size() == 100 && j.records.back().title == L"Later");
    HANDLE corrupt = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, TRUNCATE_EXISTING,
                                 FILE_ATTRIBUTE_NORMAL, nullptr);
    CHECK(corrupt != INVALID_HANDLE_VALUE);
    DWORD written = 0;
    CHECK(WriteFile(corrupt, invalid.data(), DWORD(invalid.size()), &written, nullptr));
    CloseHandle(corrupt);
    HistoryStore damaged;
    CHECK(!damaged.start(temp) && damaged.failed && damaged.records.empty());
    CHECK(damaged.begin(ChangeKind::Switch, ordinary, dest, L"Test") == backupFailed);
    Bytes check;
    CHECK(bytesFromFile(temp, check, HistoryStore::maxFile) && check == invalid);
    CHECK(DeleteFileW(temp.c_str()));
    puts("PASS read-only rules, confirmation routing, protected journal, pending recovery, conflict, "
         "cancellation, retention and corruption.");
}
static void historyRestoreTests(Model& m, const Entry& original, const Approval& off, HKEY key) {
    Model restarted;
    CHECK(restarted.journal.start(m.journal.path));
    CHECK(restarted.journal.records.size() == 2);
    CHECK(restarted.journal.records[0].before == Approval{} && restarted.journal.records[0].after == off);
    CHECK(restarted.journal.records[1].kind == ChangeKind::Undo);
    CHECK(!restarted.restore(nullptr, 1) && getApproval(User, original.name) == off);
    const wchar_t other[] = L"Different.exe /other";
    CHECK(!RegSetValueExW(key, original.name.c_str(), 0, REG_SZ, (const BYTE*)other, sizeof(other)));
    CHECK(restarted.restore(nullptr, 0) == ERROR_REVISION_MISMATCH &&
          getApproval(User, original.name) == off);
    CHECK(!RegSetValueExW(key, original.name.c_str(), 0, REG_SZ, (const BYTE*)original.cmd.c_str(),
                          DWORD((original.cmd.size() + 1) * 2)));
    CHECK(!restarted.restore(nullptr, 0) && getApproval(User, original.name) == Approval{});
    CHECK(restarted.journal.records.size() == 4 &&
          restarted.journal.records.back().kind == ChangeKind::Restore);
    Model locked;
    locked.db = m.db;
    CHECK(locked.journal.start(m.journal.path));
    HANDLE guard = CreateFileW(m.journal.path.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING,
                               FILE_ATTRIBUTE_NORMAL, nullptr);
    CHECK(guard != INVALID_HANDLE_VALUE);
    auto rc = locked.toggle(nullptr, original);
    CloseHandle(guard);
    CHECK(rc == backupFailed && getApproval(User, original.name) == Approval{});
    CHECK(m.journal.start(m.journal.path));
    puts("PASS independent session restore, original absent value, changed command rejection and "
         "locked-backup refusal.");
}
static void historyShortcutTests(Model& m, const Str& dir) {
    m.db.entries.clear();
    CHECK(!m.addShortcut(nullptr, exePath()));
    auto index = int(m.journal.records.size()) - 1;
    Inventory db;
    scanSource(db, Personal);
    CHECK(db.entries.size() == 1);
    if (m.journal.records[index].status(db) != Recovery::Ready)
        std::printf("Unexpected link status %d\n", int(m.journal.records[index].status(db)));
    CHECK(m.journal.records[index].status(db) == Recovery::Ready);
    const auto link = db.entries.front();
    Model restarted;
    CHECK(restarted.journal.start(m.journal.path));
    CHECK(!restarted.restore(nullptr, index) &&
          GetFileAttributesW(link.cmd.c_str()) == INVALID_FILE_ATTRIBUTES);
    CHECK(restarted.journal.records.back().kind == ChangeKind::Removed);
    CHECK(restarted.restore(nullptr, index) == ERROR_REVISION_MISMATCH);
    CHECK(!restarted.addShortcut(nullptr, exePath()));
    CHECK(restarted.restore(nullptr, index) == ERROR_REVISION_MISMATCH);
    index = int(restarted.journal.records.size()) - 1;
    HANDLE h = CreateFileW(link.cmd.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL,
                           nullptr);
    CHECK(h != INVALID_HANDLE_VALUE);
    DWORD n = 0;
    SetFilePointer(h, 0, nullptr, FILE_END);
    CHECK(WriteFile(h, "fixture", 7, &n, nullptr) && n == 7);
    CloseHandle(h);
    CHECK(restarted.restore(nullptr, index) == ERROR_REVISION_MISMATCH);
    CHECK(link.cmd.find(dir + L"\\Links\\") == 0 && DeleteFileW(link.cmd.c_str()));
    puts("PASS undo added shortcut after restart and refuse to remove a modified link.");
}
static void historyUiTests() {
    auto& model = app.model;
    app.act({HistoryPage});
    CHECK(app.showingHistory() && app.rows.empty());
    frame(nullptr, 680, 408, 144, false);
    app.key(VK_ESCAPE, false, false);
    CHECK(app.overview());
    auto record = [&](int i, ChangeKind action, bool original = false) {
        auto& e = model.db.entries[i];
        Record rec;
        rec.src = e.src;
        rec.name = e.name;
        rec.title = e.display;
        rec.kind = action;
        rec.before = original ? e.state : e.state.flip();
        rec.after = original ? e.state.flip() : e.state;
        CHECK(fingerprint(e, rec.signature));
        SYSTEMTIME local = {2026, 12, 6, 26, 16, WORD(10 + model.journal.records.size() * 5), 20, 0};
        FILETIME ft{};
        CHECK(SystemTimeToFileTime(&local, &ft) && LocalFileTimeToFileTime(&ft, &rec.time));
        model.journal.records.push_back(rec);
    };
    record(2, ChangeKind::Switch, true);
    record(11, ChangeKind::Switch);
    record(4, ChangeKind::Restore);
    record(5, ChangeKind::Switch, true);
    record(8, ChangeKind::Switch);
    record(0, ChangeKind::Undo);
    record(1, ChangeKind::Switch);
    frame(nullptr, 968, 743, 96, false);
    click(HistoryPage);
    CHECK(app.showingHistory() && app.rows.size() == 7);
    CHECK(!(GetWindowLongPtrW(app.edit, GWL_STYLE) & WS_VISIBLE));
    frame(L"StartupTray-History.png", 908, 715, 120, false);
    frame(L"History-dark.png", 655, 390, 144, true);
    app.key(VK_NEXT, false, false);
    CHECK(app.offset > 0);
    frame(nullptr, 655, 390, 144, true);
    click(FilterHistory, 1);
    CHECK(app.rows.size() == 5 && app.offset == 0);
    frame(nullptr, 906, 655, 96, false);
    click(RestoreItem, 6);
    CHECK(model.db.entries[1].state.enabled() && app.rows.size() == 4);
    app.key(VK_ESCAPE, false, false);
    CHECK(app.overview() && (GetWindowLongPtrW(app.edit, GWL_STYLE) & WS_VISIBLE));
    SetWindowTextW(app.edit, L"Chrome");
    app.key('H', true, false);
    CHECK(app.showingHistory() && app.query.empty());
    app.key('F', true, false);
    CHECK(app.overview());
    puts("PASS history page, filters, restore click, shortcuts, scrolling, display scale, light and dark.");
}
