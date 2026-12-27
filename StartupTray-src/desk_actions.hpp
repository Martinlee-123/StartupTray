#pragma once
namespace st {
inline bool Client::motionAllowed() {
#ifdef STARTUPTRAY_TEST
    return false;
#else
    BOOL allowed = FALSE;
    return SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &allowed, 0) && allowed;
#endif
}
inline void Client::animate(int group, const Str& id) {
    if (!motionAllowed() || !IsWindowVisible(current()))
        return;
    motionAt = GetTickCount64();
    motionGroup = group;
    motionItem = id;
    motionOpen = group >= 0 && opened[group];
    if (!SetTimer(host, motionId, 16, nullptr))
        finishMotion();
}
inline void Client::finishMotion() {
    KillTimer(host, motionId);
    if (motionGroup >= 0) {
        regions.clear();
        hover = {};
        if (focus.lane >= 0)
            focus = {};
        cancelMove();
    }
    motionGroup = -1;
    motionAt = 0;
    motionItem.clear();
    if (fade) {
        SetLayeredWindowAttributes(quick, 0, 255, LWA_ALPHA);
        SetWindowLongPtrW(quick, GWL_EXSTYLE, GetWindowLongPtrW(quick, GWL_EXSTYLE) & ~WS_EX_LAYERED);
        fade = false;
        if (preferences.value.glass)
            applyTheme(night());
    }
    offset = std::clamp(offset, 0, maxOffset());
    invalidate();
}
inline void Client::schedule() {
    KillTimer(host, delayTimer);
    if (delays.due.empty() || model.demo)
        return;
    auto when = delays.due.begin()->second;
    for (auto& pair : delays.due)
        when = std::min(when, pair.second);
    auto now = GetTickCount64();
    SetTimer(host, delayTimer, UINT(when > now ? when - now : 20), nullptr);
}
inline void Client::wakeDelays() {
    KillTimer(host, delayTimer);
    if (busy) {
        SetTimer(host, delayTimer, 1000, nullptr);
        return;
    }
#ifndef STARTUPTRAY_TEST
    if (!model.demo) {
        bool missed = false;
        auto ready = delays.take(GetTickCount64(), &missed);
        if (!ready.empty()) {
            Inventory personal;
            scanSource(personal, Personal);
            const bool allowed = personal.issues.empty() && hasTrayLogin(personal);
            for (auto& key : ready)
                if (!allowed || !delays.startDue(key))
                    missed = true;
        }
        if (missed && registered) {
            activityWarning = false;
            delayWarning = true;
            auto msg = tray;
            msg.uFlags = NIF_INFO;
            msg.dwInfoFlags = NIIF_WARNING | NIIF_NOSOUND;
            wcscpy_s(msg.szInfoTitle, tr(L"部分延迟计划已跳过", L"Delayed app skipped"));
            wcscpy_s(msg.szInfo,
                     tr(L"请在工具箱的延迟启动页核对应用和开关。", L"Check the Delay tab in Toolbox."));
            Shell_NotifyIconW(NIM_MODIFY, &msg);
        }
        schedule();
    }
#endif
}
inline void Client::initDesk(bool login) {
    hotkey.start(host, model.demo);
    if (model.demo) {
        firstUse = true;
        if (preview()) {
            timeline.start({}, true);
            Inventory sample = model.db;
            if (sample.entries.size() >= 16) {
                sample.entries[7].state = sample.entries[7].state.flip();
                sample.entries[1].state = Approval{};
                sample.entries.erase(sample.entries.begin() + 9);
                timeline.observe(sample, {});
                timeline.observe(model.db, {});
                timeline.backup.capture(model.db);
            }
        }
        return;
    }
    auto base = known(FOLDERID_LocalAppData);
    if (base.empty()) {
        profiles.failed = delays.storage.failed = true;
        return;
    }
    auto dir = base + L"\\StartupTray";
    layoutMode.start(L"layout-v1.dat");
    modeProblem =
        !layoutMode.load() || (layoutMode.configured && layoutMode.ids != vector<Str>{L"V|simple"} &&
                               layoutMode.ids != vector<Str>{L"V|pro"});
    simple = !modeProblem && layoutMode.ids == vector<Str>{L"V|simple"};
    profiles.start(dir);
    timeline.start(dir, false);
    for (const auto& r : model.journal.records)
        if (r.pending)
            ++incidentCount;
    delays.storage.start(dir + L"\\delays-v1.dat");
    welcome.start(L"intro-v1.dat");
    firstUse = welcome.load() && !welcome.configured;
    if (login && !elevated()) {
        auto now = ticksOf(nowUTC());
        signedIn = now - 600000000ULL;
        SetTimer(host, usageTimer, 60000, nullptr);
    }
    if (login && !delays.storage.records.empty() && !elevated()) {
        needApartment();
        Inventory personal;
        scanSource(personal, Personal);
        if (personal.issues.empty() && hasTrayLogin(personal)) {
            delays.arm(GetTickCount64());
            schedule();
        }
    }
}
inline bool Client::confirmAction(Str title, Str body) {
#ifdef STARTUPTRAY_TEST
    (void)title;
    (void)body;
    return model.demo;
#else
    if (preview())
        body = tr(L"演示模式 · 仅修改示例\n\n", L"Demo · Samples only\n\n") + body;
    return MessageBoxW(current(), body.c_str(), title.c_str(), MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) ==
           IDYES;
#endif
}
inline void Client::delayMenu(int i) {
    if (!workspace() || tab != DelayTab || i >= int(model.db.entries.size()) ||
        i < -int(missingDelays.size()))
        return;
    Str id = i < 0 ? missingDelays[-i - 1] : model.db.entries[i].id();
    const auto* existing = delays.get(id);
    bool active = existing && i >= 0 && delays.matches(*existing, model.db, model.demo);
    HMENU menu = CreatePopupMenu();
    if (!menu)
        return;
    if (!existing || active) {
        for (int s : {30, 60, 120}) {
            Str title = to_wstring(s) + tr(L" 秒", L" seconds");
            AppendMenuW(menu,
                        MF_STRING | (!loginReady ? MF_GRAYED : 0) |
                            (existing && waitSeconds(*existing) == s ? MF_CHECKED : 0),
                        s, title.c_str());
        }
    }
    if (active)
        AppendMenuW(menu, MF_STRING, 2, tr(L"取消延迟，恢复原开关", L"Cancel delay and restore switch"));
    if (existing)
        AppendMenuW(menu, MF_STRING, 3,
                    tr(L"仅移除计划，保留当前开关", L"Forget delay and keep current switch"));
    POINT point{};
    GetCursorPos(&point);
    int sel = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTALIGN, point.x, point.y, 0,
                             details, nullptr);
    DestroyMenu(menu);
    if (!sel)
        return;
    Str msg = id.substr(2) + L"\n";
    if (i >= 0)
        msg += clean(appPath(model.db.entries[i])).substr(0, 450) + L"\n";
    if (sel == 2)
        msg += tr(L"\n取消计划并恢复正常登录启动？", L"\nRestore normal startup at sign-in?");
    else if (sel == 3)
        msg += tr(L"\n只移除计划，当前开关不变。原先关闭的应用将保持关闭。",
                  L"\nRemove only this plan? Disabled apps will stay disabled.");
    else
        msg += tr(L"\n原开关将关闭，改由 StartupTray 随登录启动后等待 ",
                  L"\nThe original switch will be off. StartupTray will wait ") +
               to_wstring(sel) +
               tr(L" 秒再启动此应用。退出托盘或文件变化时不会启动。",
                  L" seconds after tray sign-in. The app will be skipped if the tray exits or the file "
                  L"changes.");
    if (!confirmAction(tr(L"延迟启动", L"Delayed startup"), msg))
        return;
    DWORD rc = sel == 2 || sel == 3 ? delays.cancel(current(), model, id, sel == 2)
                                    : delays.set(current(), model, model.db.entries[i], sel);
    schedule();
    read();
    notify(rc ? explain(rc) : tr(L"延迟计划已更新", L"Delay updated"), rc != 0);
}
inline void Client::deskAction(Target t) {
    if (t.act == Desk) {
        if (!full || !IsWindowVisible(current()))
            show(true);
        tab = t.i >= 0 && t.i <= LogTab ? t.i : ProfilesTab;
        act({OpenGroup, desk});
        return;
    }
    if (t.act == CheckRelease && showingSettings()) {
        busy = true;
        MessageBoxW(current(),
                    tr(L"StartupTray 0.9.9 Beta 3 · Windows "
                       L"x64\n\n新版加入左侧导航、启动统计和简洁视图，重做了快捷面板。按 Ctrl+L "
                       L"查看变动。\n\n当前没有公开更新源，不会联网检查或自动安装。此测试版未签名。升级前请在"
                       L"托盘菜单中退出旧版。",
                       L"StartupTray 0.9.9 Beta 3 · Windows x64\n\nThis build adds sidebar navigation, "
                       L"a new quick panel, app metrics and Simple view. Press Ctrl+L for activity.\n\nNo "
                       L"update service is "
                       L"configured. This unsigned build does not check online or install updates. Exit the "
                       L"previous version from the tray before upgrading."),
                    tr(L"版本与更新", L"Version and updates"), MB_OK | MB_ICONINFORMATION);
        busy = false;
        return;
    }
    if (t.act == SetHotkey) {
        busy = true;
        auto rc = DialogBoxParamW(inst, MAKEINTRESOURCEW(102), current(), QuickKey::dialog,
                                  reinterpret_cast<LPARAM>(&hotkey));
        busy = false;
        if (rc == -1)
            notify(tr(L"无法打开快捷键窗口", L"Could not open hotkey editor"), true);
        else if (rc == IDOK)
            notify(tr(L"快捷键已更新", L"Shortcut updated"));
        invalidate();
        return;
    }
    if (!workspace())
        return;
    if (t.act == ReadImpact && tab == HealthTab) {
        busy = true;
        bool ok = audit.sample(model.db, model.demo);
        busy = false;
        notify(ok ? L"" : tr(L"进程采样失败", L"Process sample unavailable"), !ok);
        return;
    }
    if (tab == LogTab && t.act == SelectLog) {
        logFilter = t.i;
        offset = 0;
        updateRows();
        notify(L"");
        return;
    }
    if (tab == LogTab && t.act == Capture) {
        busy = true;
        if (confirmAction(
                tr(L"保存启动快照", L"Save snapshot"),
                tr(L"保存当前能核对的开关状态和来源摘要，覆盖上一次手动快照？\n不保存程序本身或启动命令。",
                   L"Replace your manual snapshot with the current verifiable states? Executables and "
                   L"commands are excluded."))) {
            read();
            auto ok = timeline.backup.capture(model.db);
            if (ok)
                notify(tr(L"已保存  ", L"Saved  ") + to_wstring(timeline.backup.data.items.size()) +
                       tr(L" 项。未核实项不保存。", L" entries. Unverified items excluded."));
            else
                notify(tr(L"保存失败，未写入快照。", L"Snapshot could not be saved."), true);
        }
        busy = false;
        return;
    }
    if (tab == LogTab && t.act == RecoverAll) {
        busy = true;
        read();
        Profiles restore;
        const int skipped = timeline.prepare(model, delays, restore);
        int n = restore.changes;
        if (!n || n > 100 || profiles.snapshot.failed || model.journal.failed) {
            notify(n > 100 ? tr(L"超过 100 项，请逐项核对。", L"Over 100 changes. Review individually.")
                   : n     ? tr(L"备份不可用", L"Backup unavailable")
                           : tr(L"没有可恢复的差异，跳过 ", L"No eligible changes. Skipped ") +
                                 to_wstring(skipped),
                   n != 0);
        } else {
            Str body = localStamp(timeline.backup.data.time) + tr(L"\n将恢复 ", L"\nRestore ") +
                       to_wstring(n) + tr(L" 个个人开关，跳过 ", L" personal switches. Skipped ") +
                       to_wstring(skipped) +
                       tr(L" 项。替换上次批量恢复点。", L". Replaces the last batch restore point.");
            for (int j = 0; j < std::min(12, n); j++) {
                auto& d = restore.plan[j];
                body += L"\n" + Str(d.choice ? tr(L"开启   ", L"On   ") : tr(L"关闭   ", L"Off   ")) +
                        clean(d.item.name).substr(0, 70);
            }
            if (n > 12)
                body += L"\n…";
            if (confirmAction(tr(L"恢复快照", L"Restore snapshot"), body)) {
                int done = 0;
                restore.snapshot = profiles.snapshot;
                auto rc = restore.run(current(), model, done);
                profiles.snapshot = std::move(restore.snapshot);
                read();
                notify(rc ? explain(rc) + tr(L"  已回滚 ", L"  Rolled back ") + to_wstring(restore.rolledBack)
                          : tr(L"已恢复 ", L"Restored ") + to_wstring(done) +
                                tr(L" 项，跳过 ", L". Skipped ") + to_wstring(skipped),
                       rc != 0);
            }
        }
        busy = false;
        return;
    }
    if (tab == LogTab && (t.act == InspectDelta || t.act == RevertDelta)) {
        const auto& events = timeline.archive.data.log;
        if (t.i < 0 || t.i >= int(events.size()))
            return;
        auto event = events[t.i];
        auto id = event.value.id();
        const auto* e = model.db.find(id);
        busy = true;
        if (t.act == InspectDelta) {
            Str msg = clean(event.value.name).substr(0, 190) + L"\n" + label(event.value.src) + L"\n\n" +
                      localStamp(event.time) + L"   " + titleOf(event.kind);
            msg += event.own ? tr(L"\n匹配本工具的操作记录。", L"\nMatches a StartupTray action.")
                             : tr(L"\n外部变动，无法判断操作者及实际发生时间。",
                                  L"\nExternal change. Original time and actor unknown.");
            if (e && event.value.same(*e))
                msg += L"\n\n" + clean(appPath(*e)).substr(0, 400) + L"\n" + audit.advice(*e, model.demo);
            else
                msg += tr(L"\n原始项已变化或不可用，无法直接恢复。",
                          L"\nOriginal entry unavailable or changed.");
            MessageBoxW(current(), msg.c_str(), tr(L"发现记录", L"Detected change"),
                        MB_OK | MB_ICONINFORMATION);
        } else if (e && !delays.get(id) && event.reversible(*e) &&
                   profileAllowed(*e, healthOf(*e, model.demo))) {
            Entry target = *e;
            if (confirmAction(
                    tr(L"恢复变更前的状态", L"Revert change"),
                    clean(e->name).substr(0, 170) + L"\n" + clean(appPath(*e)).substr(0, 440) +
                        (event.before.enabled()
                             ? tr(L"\n\n重新开启该应用的登录启动？", L"\n\nEnable this startup entry?")
                             : tr(L"\n\n恢复关闭该应用的登录启动？", L"\n\nDisable this startup entry?")))) {
                auto rc = model.apply(current(), target, event.before, ChangeKind::Undo, &event.value.digest);
                read();
                notify(rc ? explain(rc) : tr(L"已恢复，详情见操作历史。", L"Restored. See History."),
                       rc != 0);
            }
        } else
            notify(tr(L"状态变化或受保护，请单独核对。", L"Changed or protected. Review manually."), true);
        busy = false;
        return;
    }
    if (t.act == DismissGuide) {
        if (!model.demo && !welcome.save({L"g|done"})) {
            notify(tr(L"无法保存引导设置", L"Could not save guide preference"), true);
            return;
        }
        firstUse = false;
        act({OpenGroup, home});
        return;
    }
    if (t.act == ProfileMode && t.i >= 0 && t.i < 3) {
        profiles.mode = t.i;
        offset = 0;
        updateRows();
        notify(L"");
        return;
    }
    if (t.act == Choice && tab == ProfilesTab) {
        bool ok = profiles.pick(t.i, t.lane - 1, model.demo);
        notify(ok ? tr(L"已保存选择，点击「应用更改」才会修改启动项",
                       L"Choice saved. Select Apply to change startup.")
                  : tr(L"未能保存选择，请检查文件", L"Could not save preference"),
               !ok);
        invalidate();
        return;
    }
    if (t.act == Period) {
        trend.days = t.i;
        updateRows();
        notify(L"");
        return;
    }
    if (t.act == PlanAlert && !model.demo) {
        act({Choose}, exePath());
        if (section == allApps)
            act({Desk, DelayTab});
        return;
    }
    busy = true;
    if (t.act == DayInfo && t.i >= 0 && t.i < trend.days) {
        auto point = trend.points[t.i];
        Str msg = trend.date(t.i) + L"\n\n" + tr(L"开启或添加  ", L"On or added  ") + to_wstring(point.on) +
                  L"    " + tr(L"关闭或移除  ", L"Off or removed  ") + to_wstring(point.off) + L"\n";
        int count = 0;
        for (auto it = model.journal.records.rbegin(); it != model.journal.records.rend(); ++it)
            if (!it->pending && localDay(it->time) == trend.today - trend.days + 1 + t.i && count++ < 12)
                msg += L"\n" + it->stamp().substr(11) + L"   " + clean(it->title).substr(0, 60) + L"   " +
                       it->description();
        if (count > 12)
            msg += tr(L"\n更多变更请查看操作历史。", L"\nSee History for more changes.");
        MessageBoxW(current(), msg.c_str(), tr(L"当日明细", L"Daily changes"), MB_ICONINFORMATION | MB_OK);
    } else if (t.act == Defer)
        delayMenu(t.i);
    else if (t.act == ApplyProfile || t.act == UndoProfile) {
        bool undo = t.act == UndoProfile;
        Str message = undo ? tr(L"恢复上次场景修改前的开关？已被外部修改的项目将跳过。",
                                L"Restore switches from before the last profile? Conflicts will be skipped.")
                           : profileName(profiles.mode) + tr(L"模式将修改 ", L" will change ") +
                                 to_wstring(profiles.changes) +
                                 tr(L" 个个人启动项。每项先备份，上一批场景快照将被替换。",
                                    L" personal startup entries. Each is backed up. This replaces the "
                                    L"previous batch snapshot.");
        int listed = 0;
        auto add = [&](const Str& label, bool on) {
            if (listed++ < 10)
                message += L"\n" + Str(on ? tr(L"开启   ", L"On   ") : tr(L"关闭   ", L"Off   ")) +
                           clean(label).substr(0, 60);
        };
        if (undo) {
            for (auto& r : profiles.snapshot.records)
                add(r.title, r.before.enabled());
        } else {
            for (auto& d : profiles.plan)
                if (d.changes())
                    add(friendlyName(d.item), d.choice == 1);
        }
        if (listed > 10)
            message += L"\n…";
        if (listed && confirmAction(tr(L"确认场景", L"Confirm profile"), message)) {
            int done = 0, skipped = 0;
            DWORD rc =
                undo ? profiles.undo(current(), model, done, skipped) : profiles.run(current(), model, done);
            read();
            Str result = tr(L"已完成 ", L"Updated ") + to_wstring(done) + tr(L" 项", L" entries");
            if (skipped)
                result += tr(L"  ·  跳过 ", L"  ·  Skipped ") + to_wstring(skipped);
            if (rc && !undo && profiles.rolledBack)
                result += tr(L"  已回滚 ", L"  Rolled back ") + to_wstring(profiles.rolledBack);
            if (rc)
                result += L"   " + explain(rc);
            notify(result, rc || skipped);
        }
    } else if (t.i >= 0 && t.i < int(model.db.entries.size())) {
        Entry e = model.db.entries[t.i];
        if (t.act == ViewItem)
            aboutEntry(e);
        else if (t.act == ReviewAllow) {
            unread.erase(e.id());
            if (unread.empty())
                section = home;
            updateRows();
            notify(tr(L"已保留现有设置", L"Current setting kept"));
        } else if (t.act == AuditSwitch || t.act == ReviewBlock) {
            bool audit = t.act == AuditSwitch;
            if ((audit && healthOf(e, model.demo) != Health::Missing) || !e.writable() ||
                !e.state.enabled() || delays.get(e.id())) {
                read();
                notify(tr(L"状态已变化，已停止操作", L"State changed. No action taken."), true);
            } else if (confirmAction(tr(L"关闭开机启动", L"Disable startup"),
                                     friendlyName(e) + L"\n" + clean(appPath(e)).substr(0, 420) +
                                         tr(L"\n\n是否阻止下次自动启动？不会删除文件。",
                                            L"\n\nBlock the next sign-in launch? Files will be kept."))) {
                auto rc = model.toggle(current(), e);
                if (!rc) {
                    unread.erase(e.id());
                    if (unread.empty() && section == recent)
                        section = home;
                }
                read();
                notify(rc ? explain(rc) : tr(L"已关闭，可从操作历史恢复", L"Disabled. Restore from History."),
                       rc != 0);
            }
        }
    }
    busy = false;
}
} // namespace st
