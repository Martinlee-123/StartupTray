#pragma once

static void regressionTests() {
    CHECK(Usage::usageRate(1, 0, 4) == -1 && Usage::usageRate(200, 100, 4) == 500);
    CHECK(Usage::usageRate(0, 200, 4) == 0 && Usage::usageRate(900, 100, 8) == 1000);
    Model m;
    sampleApps(m);
    auto& db = m.db;
    CHECK(!clearToStart(exePath()));
    CHECK(clearToStart(L"C:\\Samples\\StartupTray-Sample-NotRunning-582018D.exe"));
    Delays q;
    CHECK(!q.set(nullptr, m, db.entries[0], 30));
    q.arm(100);
    bool missed = false;
    CHECK(q.take(60100, &missed).size() == 1 && !missed);
    q.arm(100);
    CHECK(q.take(60101, &missed).empty() && missed && q.due.empty());
    q.storage.records[0].pending = true;
    q.arm(100);
    CHECK(q.due.empty());
    CHECK(!q.matches(q.storage.records.front(), db, true));
    puts("PASS per-core CPU normalization, expired delays and unconfirmed plans.");
    sampleApps(m);
    Timeline line;
    line.start({}, true);
    std::set<Str> unread;
    CHECK(!line.observe(db, {}, &unread));
    auto prior = db.entries[0].state;
    db.entries[0].state = Approval::invalid();
    db.entries[1].state = db.entries[1].state.flip();
    CHECK(line.observe(db, {}, &unread) && line.lastPartial && line.recentOn == 1);
    CHECK(line.archive.data.items.at(db.entries[0].id()).state == prior);
    CHECK(line.archive.data.log.size() == 1 && !line.observe(db, {}, &unread));
    db.entries[0].state = prior;
    CHECK(!line.observe(db, {}, &unread) && !line.lastPartial);
    auto extra = db.entries[0];
    extra.name = L"New sample";
    db.entries.push_back(extra);
    CHECK(line.observe(db, {}, &unread) && line.recentNew == 1 && unread.size() == 1);
    unread.clear();
    CHECK(!line.observe(db, {}, &unread) && unread.empty());
    db.entries.back().cmd += L" -changed";
    CHECK(line.observe(db, {}, &unread) && line.archive.data.log.back().kind == Delta::Replaced &&
          unread.empty());
    db.entries.pop_back();
    CHECK(line.observe(db, {}, &unread) && line.archive.data.log.back().kind == Delta::Removed);
    // A status family change can be logged, but cannot be applied in reverse.
    auto& flipped = db.entries[1];
    flipped.state = flipped.state.flip();
    flipped.state.bytes[0] = 7;
    CHECK(line.observe(db, {}) && !line.archive.data.log.back().reversible(flipped));
    Bytes protectedData;
    CHECK(line.archive.data.encodeData(protectedData, false));
    Snapshot roundtrip;
    CHECK(roundtrip.decodeData(protectedData, false));
    const auto originalSize = roundtrip.log.size();
    for (auto pos : {size_t(0), protectedData.size() / 2, protectedData.size() - 1}) {
        auto damaged = protectedData;
        damaged[pos] ^= 1;
        CHECK(!roundtrip.decodeData(damaged, false) && roundtrip.log.size() == originalSize);
    }
    for (int j = 0; j < 1000; ++j) {
        flipped.state = flipped.state.flip();
        CHECK(line.observe(db, {}) && line.recentOn == int(flipped.state.enabled()));
    }
    CHECK(line.archive.data.log.size() == Snapshot::limit);
    CHECK(line.backup.capture(db));
    db.entries[5].state = db.entries[5].state.flip();
    Profiles restore;
    CHECK(line.prepare(m, {}, restore) == 0 && restore.changes == 1);
    db.incomplete = 1u << User;
    CHECK(line.prepare(m, {}, restore) > 0 && !restore.changes);
    db.incomplete = 0;
    Inventory ambiguous = db;
    ambiguous.entries.push_back(db.entries[5]);
    CHECK(line.backup.capture(ambiguous) && !line.backup.data.items.count(db.entries[5].id()));
    // Simulate a failed commit without touching any real file.
    line.archive.memory = false;
    db.entries.push_back(extra);
    CHECK(!line.observe(db, {}, &unread) && line.archive.failed && unread.empty() && !line.recentNew);
    puts("PASS partial reads, reviewed alerts, alternate state families, DPAPI damage, 1000 events, snapshot "
         "ambiguity and failed commits.");

    Model simulated;
    simulated.demo = true;
    for (int j = 0; j < 100; ++j) {
        Str name = L"Game " + to_wstring(j);
        simulated.db.entries.push_back({User, name, L"C:\\Sample\\Steam.exe", name});
    }
    Profiles batch;
    batch.mode = 2;
    batch.refresh(simulated, {});
    CHECK(batch.changes == 100);
    for (int stop = 0; stop < 100; ++stop) {
        batch.failAt = stop;
        int done = -1;
        CHECK(batch.run(nullptr, simulated, done) == ERROR_CANCELLED);
        CHECK(done == 0 && batch.rolledBack == stop && batch.snapshot.records.empty());
        for (const auto& item : simulated.db.entries)
            CHECK(item.state == Approval{});
    }
    puts("PASS 100 batch interruption points and 4950 reverted switches.");
}

// Force all 151 clock positions with real GDI paint, including the original failure size.
static void animationTests() {
    sampleApps(app.model);
    app.firstUse = false;
    app.section = Screen::home;
    app.full = true;
    app.opened.fill(false);
    app.opened[Office] = true;
    app.read(true);
    int frames = 0, cards = 0;
    for (int mode : {0, 1, 2}) {
        int width = mode == 0 ? 968 : mode == 1 ? 655 : 740;
        int height = mode == 0 ? 845 : mode == 1 ? 390 : 520;
        app.preferences.value.compact = mode == 2;
        for (bool opening : {true, false}) {
            app.opened[Office] = opening;
            app.motionGroup = Office;
            app.motionOpen = opening;
            app.motionAt = GetTickCount64() - 500;
            for (int ms = 0; ms <= 150; ++ms) {
                app.fixedFrame = app.motionAt + ms;
                app.offset = mode == 0 ? 0 : mode == 1 ? ms % 100 : 23;
                frame(nullptr, width, height, 96 + mode * 24, !opening);
                CHECK(!app.paintTime);
                ++frames;
                for (auto& a : app.regions) {
                    if (a.t.lane < 0 || a.t.act != Info)
                        continue;
                    ++cards;
                    CHECK(a.rect.h == app.itemStep() - 8);
                    for (auto& b : app.regions) {
                        if (b.t.act != Fold)
                            continue;
                        CHECK(a.rect.y >= b.rect.y + b.rect.h || b.rect.y >= a.rect.y + a.rect.h);
                    }
                }
            }
            app.pressed = {Info, 3, Office};
            app.trackMove(150, 340);
            CHECK(!app.dragging() && app.pressed.act == None);
            app.pressed = {Modify, 3, Office};
            app.finishMotion();
            CHECK(app.regions.empty() && app.pressed.act == None && app.motionGroup < 0);
            app.fixedFrame = 0;
        }
    }
    app.preferences.value.compact = false;
    CHECK(cards > 0 && frames == 906);
    printf("PASS %d GDI animation frames, %d whole cards, scroll, clipping, drag and stale click checks.\n",
           frames, cards);
}
