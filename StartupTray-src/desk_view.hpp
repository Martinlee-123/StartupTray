#pragma once
namespace st {
inline void Screen::refreshDesk() {
    rows.clear();
    missing = uncertain = 0;
    if (section == recent)
        tab = NewTab;
    if (tab == LogTab) {
        auto& data = timeline.archive.data;
        for (int i = int(data.log.size()) - 1; i >= 0; --i) {
            auto& e = data.log[i];
            if (!logFilter || (logFilter == 1 && !e.own) || (logFilter == 2 && e.rebound()))
                rows.push_back(i);
        }
        return;
    }
    if (tab == HealthTab)
        audit.group(model.db);
    if (tab == TrendTab) {
        trend.count(model.journal.records, trend.days);
        return;
    }
    if (tab == GuideTab || tab == AlertsTab || tab == SourcesTab)
        return;
    if (tab == NewTab) {
        for (int i = 0; i < int(model.db.entries.size()); ++i)
            if (unread.count(model.db.entries[i].id()))
                rows.push_back(i);
        return;
    }
    profiles.refresh(model, delays.reserved());
    missingDelays.clear();
    if (tab == DelayTab) {
        loginReady = model.demo || hasTrayLogin(model.db);
        delaySupported.assign(model.db.entries.size(), false);
        delayActive.assign(model.db.entries.size(), false);
        for (auto& record : delays.storage.records)
            if (!model.db.find(record.id())) {
                missingDelays.push_back(record.id());
                rows.push_back(-int(missingDelays.size()));
            }
    }
    for (int i = 0; i < int(profiles.plan.size()); i++) {
        auto& d = profiles.plan[i];
        if (d.health == Health::Missing)
            ++missing;
        if (d.health == Health::Unverified)
            ++uncertain;
        if (tab == DelayTab) {
            auto old = delays.get(d.item.id());
            if (old)
                delayActive[i] = delays.matches(*old, model.db, model.demo);
            else if (d.item.state.enabled() && d.eligible)
                delaySupported[i] = !delayStamp(d.item, model.demo).empty();
        }
        rows.push_back(i);
    }
    if (tab == HealthTab && usageOrder && ticksOf(audit.sampled)) {
        // Keep unsampled apps last. Row IDs remain original inventory indices.
        vector<ULONGLONG> score(rows.size());
        for (const auto i : rows) {
            auto point = audit.samples.find(lower(appPath(model.db.entries[i])));
            if (point != audit.samples.end() && point->second.count)
                score[i] = 1 + (usageOrder == 1 ? point->second.cpu : point->second.ram);
        }
        std::stable_sort(rows.begin(), rows.end(), [&](int i, int j) { return score[i] > score[j]; });
        return;
    }
    auto rank = [&](int i) {
        if (i < 0)
            return -1;
        auto& d = profiles.plan[i];
        if (tab == DelayTab)
            return delays.get(d.item.id()) ? 0 : delaySupported[i] ? 1 : 2;
        if (tab == HealthTab)
            return d.health == Health::Missing      ? 0
                   : audit.copies(d.item) > 1       ? 1
                   : d.health == Health::Unverified ? 2
                                                    : 3;
        return d.eligible ? 0 : 1;
    };
    std::stable_sort(rows.begin(), rows.end(), [&](int i, int j) { return rank(i) < rank(j); });
}
inline void Screen::drawAlerts(Canvas& g, const Palette& p) {
    const int w = width, h = height;
    const int left = std::max(20, (w - 790) / 2), span = w - left * 2;
    if (!rail) {
        if (control({OpenGroup, home}, {16, 10, 88, 38}))
            g.round({16, 10, 88, 38}, 8, p.hover);
        g.arrow(30, 29, p.active, -1);
        g.text(tr(L"返回", L"Back"), {45, 10, 55, 38}, 14, p.active, true);
    }
    g.text(tr(L"通知中心", L"Notifications"), {rail ? left : 116, 7, w - 270, 45}, 22, p.ink, true);
    Box refresh{w - left - 112, 12, 112, 35};
    g.round(refresh, 9, control({Refresh}, refresh) ? p.hover : p.soft);
    g.refresh(refresh.x + 19, 29, p.active);
    g.text(tr(L"刷新", L"Refresh"), {refresh.x + 37, 12, 70, 35}, 13, p.active, true);
    const int pitch = std::min(95, (h - 105) / 4);
    auto card = [&](int index, Glyph glyph, const Str& title, const Str& description, Target jump,
                    bool attention) {
        Box b{left, 60 + pitch * index, span, pitch - 7};
        const int mid = b.y + b.h / 2;
        g.panel(b, p, control(jump, b), 12);
        const auto tone = attention ? p.alert : p.active;
        g.round({left + 16, mid - 18, 36, 36}, 11, blend(p.surface, tone, 11));
        symbol(g, glyph, left + 34, mid, tone);
        g.text(title, {left + 67, mid - 24, span - 120, 24}, 15, p.ink, true);
        g.text(description, {left + 67, mid, span - 120, 24}, 13, attention ? tone : p.muted);
        g.arrow(left + span - 27, mid, p.active);
    };
    card(0, Glyph::Bell, tr(L"新增启动项", L"New startup apps"),
         !unread.empty() ? to_wstring(unread.size()) + tr(L" 项待处理，点击逐一核对", L" awaiting review")
         : reminders     ? tr(L"暂无待处理项，查看最近的变动", L"Nothing pending. View recent changes.")
                         : tr(L"提醒已关闭，前往设置", L"Alerts are off. Open Settings."),
         !unread.empty() ? Target{ReviewNew}
         : reminders     ? Target{Desk, LogTab}
                         : Target{SettingsPage},
         !unread.empty());
    int rebounds = 0;
    for (const auto& change : timeline.archive.data.log)
        rebounds += change.rebound();
    card(1, Glyph::Timeline, tr(L"重新开启记录", L"Re-enabled apps"),
         to_wstring(rebounds) + tr(L" 条历史记录，点击查看时间线", L" events in your saved timeline"),
         {SelectLog, 2}, false);
    card(2, Glyph::Pulse, tr(L"读取与备份", L"Scan and backup"),
         preview() ? tr(L"演示使用示例数据，未扫描本机", L"Sample data only. No live scan.")
                   : scanSummary() + (partial() ? tr(L" · 有提示，请核对", L" · Review diagnostics")
                                                : tr(L" · 暂无异常提示", L" · No warnings")),
         {Desk, SourcesTab}, partial());
    card(3, Glyph::Options, tr(L"版本与更新", L"Version and updates"),
         updateStatus != UpdateStatus::Idle ? updateSummary()
         : preview() ? tr(L"演示模式不联网", L"Offline demo")
                     : tr(L"前往设置，手动检查 GitHub 版本", L"Check GitHub manually in Settings."),
         {SettingsPage}, updateStatus == UpdateStatus::Newer || updateStatus == UpdateStatus::Unknown);
    g.text(note.empty()
               ? tr(L"仅显示本机记录，点击卡片查看详情。", L"Local history only. Select a card for details.")
               : note,
           {left, h - 43, span, 37}, 12, fail ? p.alert : p.muted);
}
inline void Screen::drawSources(Canvas& g, const Palette& p) {
    const int w = width, h = height;
    const int left = std::max(20, (w - 790) / 2), span = w - 2 * left, right = w - left;
    const bool compact = h < 490;
    auto button = [&](Target t, Box b, const Str& title) {
        g.round(b, 9, control(t, b) ? p.hover : p.soft);
        g.text(title, b, 13, p.active, true, DT_CENTER);
    };
    button({Desk, AlertsTab}, {left, 13, 96, 35}, tr(L"‹ 通知中心", L"‹ Alerts"));
    g.text(tr(L"启动来源", L"Startup sources"), {left + 110, 7, span - 240, 46}, 21, p.ink, true);
    button({Refresh}, {right - 112, 13, 112, 35}, tr(L"重新读取  F5", L"Retry  F5"));
    const int summaryHeight = compact ? 41 : 69;
    g.wash({left, 59, span, summaryHeight}, p.soft, blend(p.bg, p.soft, 44), 12);
    const auto summary =
        model.demo ? tr(L"演示模式 · 仅示例数据", L"Demo · sample data only") : scanSummary();
    g.text(summary, {left + 16, 59, span - 32, compact ? 41 : 39}, 15, p.ink, true);
    if (!compact)
        g.text(model.db.incomplete ? tr(L"未读的项目可能仍在自启动。请在 Windows 设置中核对。",
                                        L"Unread apps may still start. Review them in Windows Settings.")
                                   : tr(L"数量为各来源的条目数，开关状态未知的条目单独标出。",
                                        L"Counts include entries with unknown switch states."),
               {left + 16, 92, span - 32, 27}, 12, model.db.incomplete ? p.alert : p.muted);
    std::array<int, 5> counts{}, unknown{};
    for (const auto& e : model.db.entries) {
        ++counts[e.src];
        unknown[e.src] += !e.state.known();
    }
    const int top = 68 + summaryHeight, pitch = std::min(83, (h - top - 56) / 5);
    for (int i = 0; i < 5; ++i) {
        const auto source = Source(i);
        const bool failed = (model.db.incomplete & (1u << i)) != 0;
        const bool denied = (model.db.denied & (1u << i)) != 0;
        const int y = top + pitch * i, mid = y + (pitch - 6) / 2;
        g.panel({left, y, span, pitch - 6}, p, false, 10);
        const auto tone = failed ? p.alert : p.active;
        symbol(g, folder(source) ? Glyph::Folder : Glyph::Layers, left + 28, mid, tone);
        g.text(label(source), {left + 54, mid - 14, span - 348, 28}, 14, p.ink, true);
        Str state;
        if (failed) {
            state = denied ? tr(L"拒绝访问", L"Access denied") : tr(L"未读完整", L"Incomplete");
            if (auto code = model.db.sourceError[i])
                state += L" (" + to_wstring(code) + L")";
        } else if (unknown[i])
            state = tr(L"状态未知 ", L"Unknown ") + to_wstring(unknown[i]);
        else
            state = model.demo ? tr(L"示例", L"Sample") : tr(L"读取完成", L"Complete");
        Str amount = failed && !counts[i] ? L"—" : to_wstring(counts[i]) + tr(L" 项", L" items");
        g.text(amount, {right - 295, mid - 14, 95, 28}, 13, p.muted, false, DT_RIGHT);
        g.text(state, {right - 192, mid - 14, 174, 28}, 13, failed || unknown[i] ? p.alert : p.active, true,
               DT_RIGHT);
    }
    button({Problem}, {left, h - 45, 161, 34}, tr(L"读取与备份详情", L"Scan and backup"));
    if (!model.demo)
        button({Windows}, {right - 195, h - 45, 195, 34},
               tr(L"Windows 启动设置  ↗", L"Windows startup settings"));
    if (!note.empty())
        g.text(note, {left + 172, h - 45, span - 382, 34}, 12, fail ? p.alert : p.muted);
}
inline void Screen::drawDesk(Canvas& g, const Palette& p) {
    if (tab == SourcesTab) {
        drawSources(g, p);
        return;
    }
    if (tab == AlertsTab) {
        drawAlerts(g, p);
        return;
    }
    int w = width, h = height;
    auto hot = [&](Target t, Box b) {
        regions.push_back({t, b});
        return hover == t || focus == t || pressed == t;
    };
    auto button = [&](Target t, Box b, const Str& title, bool active = false, bool enabled = true) {
        bool over = enabled && hot(t, b);
        g.round(b, 8, enabled ? (active ? p.active : over ? p.hover : p.soft) : p.bar);
        if (over)
            g.round({b.x + 11, b.y + b.h - 3, b.w - 22, 2}, 1, active ? p.accentText : p.active);
        g.text(title, b, 13, !enabled ? p.muted : active ? p.accentText : p.active, true, DT_CENTER);
    };
    const wchar_t* tabs[] = {tr(L"场景切换", L"Profiles"), tr(L"启动体检", L"Health"),
                             tr(L"延迟启动", L"Delay"),    tr(L"变更趋势", L"Trends"),
                             tr(L"使用指南", L"Guide"),    tr(L"时间线", L"Timeline")};
    if (rail) {
        g.text(tab == NewTab ? tr(L"新增启动项", L"New startup apps") : tabs[tab], {22, 6, w - 393, 48}, 23,
               p.ink, true);
        if (tab != NewTab) {
            const wchar_t* hints[] = {tr(L"办公、游戏、精简和自定义场景分别保存选择。",
                                         L"Save separate choices for Work, Gaming, Minimal and Custom."),
                                      tr(L"查看目标文件、重复路径和运行中的资源占用。",
                                         L"Check app files, shared paths and resource usage."),
                                      tr(L"将不急着用的应用推迟到登录一段时间后再打开。",
                                         L"Let less urgent apps start a little later after sign-in."),
                                      tr(L"按天查看开启、关闭和恢复操作的次数。",
                                         L"See daily counts for enabled, disabled and restored items."),
                                      tr(L"从常用应用开始，熟悉分组、场景和恢复操作。",
                                         L"Explore pins, groups, profiles and recovery."),
                                      tr(L"追踪启动项的新增、移除和开关变化。",
                                         L"Track added or removed apps and changes to startup status.")};
            constexpr Glyph symbols[] = {Glyph::Layers, Glyph::Pulse, Glyph::Delay,
                                         Glyph::Trend,  Glyph::Guide, Glyph::Timeline};
            g.wash({20, 58, w - 40, 42}, p.soft, blend(p.bg, p.soft, 35), 11);
            symbol(g, symbols[tab], 43, 79, p.active);
            g.text(hints[tab], {65, 58, w - 102, 42}, 13, p.ink);
        }
    } else {
        if (hot({OpenGroup, home}, {18, 11, 77, 38}))
            g.round({18, 11, 77, 38}, 7, p.hover);
        g.arrow(31, 30, p.active, -1);
        g.text(tr(L"返回", L"Back"), {43, 11, 50, 38}, 14, p.active, true);
        g.fill({99, 20, 1, 20}, p.edge);
        g.text(tab == NewTab ? tr(L"新增启动项", L"New startup apps") : tr(L"启动工具箱", L"Toolbox"),
               {116, 8, 250, 42}, 20, p.ink, true);
    }
    if (preview())
        g.text(tr(L"仅演示", L"Demo"), {w - 360, 13, 90, 32}, 12, p.muted, false, DT_RIGHT);
    button({tab == NewTab ? MarkRead : HistoryPage}, {w - 248, 13, 113, 34},
           tab == NewTab ? tr(L"全部已读", L"Mark read") : tr(L"操作历史", L"History"));
    button({Refresh}, {w - 123, 13, 103, 34}, tr(L"刷新", L"Refresh"));
    if (tab != NewTab && !rail) {
        g.round({20, 58, w - 40, 42}, 9, p.bar);
        for (int j = 0; j < 6; j++) {
            int x = 24 + (w - 48) * j / 6;
            Box b{x, 62, 24 + (w - 48) * (j + 1) / 6 - x, 34};
            bool over = hot({Desk, j}, b);
            if (j == tab || over)
                g.round(b, 7, j == tab ? p.surface : p.hover);
            g.text(tabs[j], b, 14, j == tab ? p.active : p.muted, j == tab, DT_CENTER);
            if (j == tab || focus == Target{Desk, j})
                g.round({x + b.w / 2 - 17, 94, 34, 2}, 1, p.active);
        }
    }
    Str help;
    if (tab == LogTab) {
        const wchar_t* labels[] = {tr(L"全部", L"All"), tr(L"外部变动", L"External"),
                                   tr(L"重新开启", L"Re-enabled")};
        for (int j = 0; j < 3; j++)
            button({SelectLog, j}, {20 + 98 * j, 108, 92, 34}, labels[j], logFilter == j);
        button({Capture}, {w - 288, 108, 131, 34}, tr(L"保存快照", L"Snapshot"), false,
               !timeline.backup.failed);
        button({RecoverAll}, {w - 151, 108, 131, 34}, tr(L"恢复快照", L"Restore…"), false,
               !timeline.backup.failed && ticksOf(timeline.backup.data.time));
        help = timeline.archive.failed || timeline.backup.failed
                   ? tr(L"记录无法读写，原始文件已保留。", L"Storage unavailable. Original files preserved.")
                   : (timeline.lastPartial ? tr(L"部分来源未读取。", L"Partial scan. ") : Str()) +
                         (ticksOf(timeline.backup.data.time)
                              ? tr(L"快照  ", L"Snapshot  ") + localStamp(timeline.backup.data.time) +
                                    L"    ·    "
                              : Str()) +
                         tr(L"按发现时间记录，外部变动无法确定操作者。",
                            L"Detection time only. External actor unknown.");
    } else if (tab == ProfilesTab) {
        const int pitch = std::min(101, (w - 328) / 4);
        for (int j = 0; j < 4; ++j)
            button({ProfileMode, j}, {20 + j * pitch, 111, pitch - 5, 35}, profileName(j),
                   profiles.mode == j);
        int num = profiles.changes;
        button({UndoProfile}, {w - 301, 111, 125, 35}, tr(L"恢复上次场景", L"Restore last"), false,
               !profiles.snapshot.failed && !profiles.snapshot.records.empty());
        button({ApplyProfile}, {w - 165, 111, 145, 35}, tr(L"应用更改  ", L"Apply  ") + to_wstring(num), true,
               num > 0 && num <= 100 && !profiles.failed && !profiles.snapshot.failed &&
                   !model.journal.failed);
        g.text(profiles.mode == 3 ? tr(L"自定义默认全部保留。逐项选择开关，确认后才生效。",
                                       L"Custom starts with Keep. Choose switches, then confirm to apply.")
                                  : tr(L"个人应用  ·  先预览，再应用。保留表示不修改。",
                                       L"Personal apps only. Keep leaves the current setting unchanged."),
               {22, 146, w - 40, 22}, 12, p.muted);
        help = tr(L"选择会自动保存。系统、安全、未知和全局项不参与场景。",
                  L"Choices are saved. System, security, unknown and machine items are excluded.");
        if (num > 100)
            help = tr(L"每次最多 100 项，请将部分项目设为保留。",
                      L"Limit is 100 changes. Set more entries to Keep.");
        if (profiles.failed || profiles.snapshot.failed || model.journal.failed)
            help = tr(L"配置或备份不可用，已暂停应用。", L"Settings or backup unavailable. Changes paused.");
    } else if (tab == HealthTab) {
        if (ticksOf(audit.sampled)) {
            const wchar_t* options[] = {tr(L"优先核对", L"Health"), tr(L"累计 CPU ↓", L"CPU time ↓"),
                                        tr(L"内存 ↓", L"RAM ↓")};
            int pitch = std::min(124, (w - 196) / 3);
            for (int i = 0; i < 3; ++i)
                button({SortUsage, i}, {20 + pitch * i, 108, pitch - 6, 34}, options[i], usageOrder == i);
        } else
            g.text(tr(L"缺失  ", L"Missing  ") + to_wstring(missing) +
                       tr(L"     待核实  ", L"     Unverified  ") + to_wstring(uncertain) +
                       tr(L"     同路径  ", L"     Shared paths  ") + to_wstring(audit.duplicateCount),
                   {23, 103, w - 201, 44}, 14, missing ? p.alert : p.ink, true);
        button({ReadImpact}, {w - 166, 108, 146, 34}, tr(L"采样进程占用", L"Sample usage"));
        help = ticksOf(audit.sampled) ? Str(audit.loginSample ? tr(L"登录样本  ", L"Sign-in sample  ")
                                                              : tr(L"手动样本  ", L"Sample  ")) +
                                            localStamp(audit.sampled) +
                                            tr(L"  ·  进程累计 CPU 和工作集，无法据此判断开机耗时。",
                                               L"  ·  Process CPU and RAM. Startup duration is not measured.")
                                      : tr(L"点应用查看建议、签名和路径。相同目标的启动参数可能不同。",
                                           L"Select an app for suggestions and signatures. Shared targets "
                                           L"may use different options.");
    } else if (tab == DelayTab) {
        if (!loginReady)
            button({PlanAlert}, {w - 206, 108, 185, 33},
                   tr(L"设置本工具随登录运行", L"Start tray at sign-in"));
        g.text(!loginReady ? tr(L"需先让 StartupTray 登录后驻留。", L"Allow StartupTray to start at sign-in.")
                           : tr(L"从托盘随登录启动时开始计时，选择应用设置延迟。",
                                L"Delay starts when the tray launches at sign-in."),
               {22, 101, w - (loginReady ? 44 : 244), 47}, 13, p.muted);
        help =
            delays.storage.failed
                ? tr(L"无法读取延迟计划，请检查本地文件。", L"Delay file unavailable. Check local settings.")
                : tr(L"仅限无参数的个人桌面应用。退出取消本次等待，超时 30 秒后跳过。",
                     L"Personal GUI apps only. Exit cancels waits. Over 30 seconds late skips the launch.");
    } else if (tab == NewTab) {
        g.text(tr(L"发现新增项，选择保留或阻止下次自启动。",
                  L"Keep the existing state or block startup at the next sign-in."),
               {21, 54, w - 42, 38}, 13, p.muted);
        help = tr(L"保留只会标记已读。阻止会先备份，随后可从历史恢复。",
                  L"Keep marks an item as reviewed. Block saves a backup for restore.");
    } else if (tab == GuideTab) {
        const wchar_t* titles[] = {tr(L"把常用软件放到托盘", L"Pin your everyday apps"),
                                   tr(L"给启动项分组", L"Organize startup apps"),
                                   tr(L"分场景调整开关", L"Choose a profile"),
                                   tr(L"随时核对和恢复", L"Review or restore")};
        const wchar_t* body[] = {
            tr(L"点卡片右上角图钉。单击托盘纸飞机，快速切换。",
               L"Pin a card, then click the paper plane in the tray for quick switches."),
            tr(L"右键改分类，拖动排序。点卡片查看程序用途。",
               L"Right-click to regroup, drag to sort, or click to see the purpose."),
            tr(L"选择场景或自定义开关。预览后确认，下次登录生效。",
               L"Preview a preset or custom profile, then confirm for your next sign-in."),
            tr(L"Ctrl + H 查看历史。Ctrl + 逗号 设置全局快捷键。",
               L"Ctrl + H opens history. Ctrl + comma opens hotkey settings.")};
        int pitch = std::min(101, (h - 163) / 4);
        for (int i = 0; i < 4; i++) {
            int y = 108 + i * pitch, mid = y + (pitch - 5) / 2;
            g.round({20, y, w - 40, pitch - 5}, 9, p.surface);
            g.round({37, mid - 15, 30, 30}, 15, p.soft);
            g.text(to_wstring(i + 1), {37, mid - 15, 30, 30}, 14, p.active, true, DT_CENTER);
            g.text(titles[i], {83, mid - 22, w - 119, 23}, 14, p.ink, true);
            g.text(body[i], {83, mid, w - 119, 22}, 12, p.muted);
        }
        help = tr(L"按 F1 可随时重看引导。", L"Press F1 to replay the tour.");
    } else if (tab == TrendTab) {
        for (int i = 0; i < 2; i++)
            button({Period, i ? 30 : 7}, {w - 200 + 92 * i, 110, 86, 32},
                   i ? tr(L"30 天", L"30 days") : tr(L"7 天", L"7 days"), trend.days == (i ? 30 : 7));
        g.text(tr(L"启动项变更  ", L"Changes  ") + to_wstring(trend.total.count()), {23, 104, w - 243, 42},
               16, p.ink, true);
        int floor = h - 88, upper = 198, span = w - 90;
        g.round({20, 151, w - 40, h - 212}, 11, p.surface);
        auto orange = dark ? RGB(249, 177, 98) : RGB(215, 107, 42);
        for (int j = 0; j < 2; j++) {
            int x = 43 + j * 180;
            g.round({x, 169, 10, 10}, 3, j ? orange : p.active);
            g.text((j ? tr(L"关闭或移除  ", L"Off or removed  ") : tr(L"开启或添加  ", L"On or added  ")) +
                       to_wstring(j ? trend.total.off : trend.total.on),
                   {x + 17, 160, 158, 28}, 13, p.muted);
        }
        for (int k = 0; k < 4; k++)
            g.fill({40, upper + (floor - upper) * k / 3, w - 80, 1}, p.edge);
        for (int i = 0; i < trend.days; i++) {
            int l = 45 + span * i / trend.days, r = 45 + span * (i + 1) / trend.days, x = (l + r) / 2;
            int size = std::min(42, r - l - 6);
            const auto& a = trend.points[i];
            int high = std::max(1, floor - upper - 21);
            int blue = MulDiv(high, a.on, trend.peak), red = MulDiv(high, a.off, trend.peak);
            if (hot({DayInfo, i}, {l, upper, r - l, floor - upper + 1}))
                g.round({l + 1, upper, r - l - 2, floor - upper}, 5, p.soft);
            if (blue)
                g.round({x - size / 2, floor - blue, size, blue}, 3, p.active);
            if (red)
                g.round({x - size / 2, floor - blue - red, size, red}, 3, orange);
            if (a.count())
                g.text(to_wstring(a.count()), {l, floor - blue - red - 21, r - l, 20}, 11, p.ink, true,
                       DT_CENTER);
            if (trend.days == 7 || i % 6 == 0 || i == 29)
                g.text(trend.date(i), {x - 30, floor + 1, 60, 24}, 11, p.muted, false, DT_CENTER);
        }
        if (!trend.total.count())
            g.text(tr(L"这段时间没有已确认的变更", L"No confirmed changes in this period"),
                   {40, upper, w - 80, floor - upper}, 14, p.muted, false, DT_CENTER);
        help = tr(L"按本地日期统计最近 100 条历史中的操作次数，点图表看每日明细。",
                  L"Daily operations from the last 100 records. Select a day for details.");
    }
    if (rows.empty() && tab != TrendTab && tab != GuideTab)
        g.text(tr(L"暂无可显示的项目", L"No items to show"), {20, top(), w - 40, h - top() - bottom()}, 14,
               p.muted, false, DT_CENTER);
    for (int j = 0; j < page && offset + j < int(rows.size()); ++j) {
        int index = rows[offset + j], y = top() + rowH() * j, mid = y + (rowH() - 6) / 2;
        g.round({20, y, w - 40, rowH() - 6}, 10, p.edge);
        g.round({21, y + 1, w - 42, rowH() - 8}, 9, p.surface);
        if (tab == LogTab) {
            const auto& event = timeline.archive.data.log.at(index);
            const auto& x = event.value;
            auto item = model.db.find(x.id());
            bool ready = item && event.reversible(*item) && !delays.get(x.id()) &&
                         profileAllowed(*item, healthOf(*item, model.demo));
            int column = std::min(200, w / 4);
            Box entry{22, y + 2, w - 179, rowH() - 10};
            if (hot({InspectDelta, index}, entry))
                g.round(entry, 8, p.hover);
            auto color = event.rebound() ? p.alert : p.active;
            g.round({33, mid - 5, 10, 10}, 5, color);
            g.text(localStamp(event.time).substr(5, 5) + L"  " + localStamp(event.time).substr(12, 5),
                   {55, mid - 21, column - 50, 21}, 13, p.ink, true);
            g.text(event.own ? tr(L"本工具操作", L"StartupTray") : tr(L"外部变动", L"External"),
                   {55, mid, column - 50, 21}, 12, p.muted);
            g.text(clean(x.name), {column + 6, mid - 23, w - column - 176, 23}, 15, p.ink, true);
            g.text(Str(titleOf(event.kind)) + L"   ·   " + cardSource(x.src),
                   {column + 6, mid + 1, w - column - 177, 21}, 12, color);
            if (ready)
                button({RevertDelta, index}, {w - 149, mid - 16, 112, 32},
                       event.before.enabled() ? tr(L"恢复开启", L"Enable…") : tr(L"恢复关闭", L"Disable…"));
            else
                button({InspectDelta, index, 1}, {w - 149, mid - 16, 112, 32}, tr(L"查看详情", L"Details"));
            continue;
        }
        if (index < 0) {
            g.text(tr(L"启动项已移除或无法读取  ·  ", L"Unavailable  ·  ") +
                       missingDelays[-index - 1].substr(2),
                   {40, y, w - 245, rowH() - 6}, 13, p.muted);
            button({Defer, index}, {w - 171, mid - 16, 132, 32}, tr(L"移除计划", L"Forget delay"));
            continue;
        }
        auto& e = model.db.entries[index];
        int boundary = w - (tab == ProfilesTab ? 274 : tab == NewTab ? 212 : 186);
        Box b{23, y + 1, boundary - 26, rowH() - 8};
        if (hot({ViewItem, index}, b))
            g.round(b, 8, p.hover);
        auto icon = cache.get(e, model.demo).icon;
        if (icon)
            g.icon(icon, 36, mid - 15, 30);
        else {
            const COLORREF colors[] = {RGB(20, 111, 182), RGB(32, 145, 109), RGB(115, 86, 183),
                                       RGB(14, 125, 164), RGB(30, 103, 194), RGB(183, 81, 44),
                                       RGB(181, 69, 111), RGB(31, 126, 124), RGB(26, 139, 88),
                                       RGB(85, 104, 137), RGB(164, 113, 36)};
            int tint = classify(e).group;
            g.round({36, mid - 15, 30, 30}, 8, colors[std::clamp(tint, 0, 10)]);
            g.text(friendlyName(e).substr(0, 1), {36, mid - 15, 30, 30}, 15, RGB(255, 255, 255), true,
                   DT_CENTER);
        }
        Str desc = cardSource(e.src) + L"   ·   " +
                   (e.state.enabled() ? tr(L"已开启", L"On")
                    : e.state.known() ? tr(L"已关闭", L"Off")
                                      : tr(L"未知", L"Unknown"));
        if (tab == HealthTab)
            desc = (audit.copies(e) > 1 ? tr(L"同路径  ·  ", L"Same path  ·  ") : Str()) +
                   (ticksOf(audit.sampled) ? audit.impact(e) : audit.advice(e, model.demo));
        if (tab == DelayTab)
            desc = appPath(e);
        int reserve = tab == HealthTab ? 100 : 0;
        g.text(friendlyName(e), {80, mid - 23, boundary - 94 - reserve, 25}, 14, p.ink, true);
        g.text(desc, {80, mid, boundary - 90, 23}, 12, p.muted);
        if (tab == NewTab) {
            button({ReviewAllow, index}, {w - 202, mid - 16, 74, 32}, tr(L"保留", L"Keep"));
            button({ReviewBlock, index}, {w - 119, mid - 16, 82, 32}, tr(L"阻止", L"Block"), true,
                   e.writable() && e.state.enabled() && !delays.get(e.id()));
            continue;
        }
        auto& d = profiles.plan[index];
        if (tab == ProfilesTab) {
            if (d.eligible) {
                const wchar_t* options[] = {tr(L"保留", L"Keep"), tr(L"关闭", L"Off"), tr(L"开启", L"On")};
                for (int a = 0; a < 3; ++a)
                    button({Choice, index, a}, {w - 265 + 78 * a, mid - 16, 72, 32}, options[a],
                           a == d.choice + 1);
                if (d.changes())
                    g.round({20, mid - 13, 4, 26}, 2, p.active);
            } else
                g.text(tr(L"已排除", L"Excluded"), {w - 238, mid - 16, 188, 32}, 13, p.muted, false,
                       DT_RIGHT);
        } else if (tab == HealthTab) {
            g.text(healthLabel(d.health), {boundary - 105, mid - 23, 97, 24}, 12,
                   d.health == Health::Missing ? p.alert : p.muted, true, DT_RIGHT);
            if (d.health == Health::Missing && e.writable() && e.state.enabled() && !delays.get(e.id()))
                button({AuditSwitch, index}, {w - 170, mid - 16, 132, 32}, tr(L"确认关闭…", L"Disable…"));
            else
                button({ViewItem, index, 1}, {w - 170, mid - 16, 132, 32}, tr(L"查看详情", L"Details"));
        } else if (tab == DelayTab) {
            if (auto r = delays.get(e.id())) {
                auto text = delayActive[index]
                                ? to_wstring(waitSeconds(*r)) + tr(L" 秒  ·  编辑", L" s  ·  Edit")
                                : tr(L"已变化  ·  核对", L"Review");
                button({Defer, index}, {w - 171, mid - 16, 132, 32}, text, true);
            } else if (delaySupported[index])
                button({Defer, index}, {w - 171, mid - 16, 132, 32}, tr(L"设置延迟", L"Set delay"), false,
                       loginReady);
            else {
                auto reason = !d.eligible          ? tr(L"已排除", L"Excluded")
                              : !e.state.enabled() ? tr(L"当前已关闭", L"Currently off")
                                                   : tr(L"不支持此命令", L"Unsupported");
                g.text(reason, {w - 189, mid - 16, 143, 32}, 13, p.muted, false, DT_RIGHT);
            }
        }
    }
    g.fill({0, h - 49, w, 49}, p.bar);
    bool guide = tab == GuideTab;
    if (guide) {
        button({DismissGuide}, {w - 290, h - 42, 110, 34}, tr(L"返回首页", L"Overview"));
        button({StartTour}, {w - 170, h - 42, 150, 34}, tr(L"新手引导  ·  F1", L"Guided tour  ·  F1"), true);
    }
    g.text(note.empty() ? help : note, {22, h - 48, w - (guide ? 331 : 44), 47}, 12,
           fail ? p.alert : p.muted);
}
} // namespace st
