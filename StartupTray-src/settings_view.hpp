#pragma once
namespace st {
inline void Screen::drawSettings(Canvas& g, const Palette& p) {
    const int w = width, h = height;
    const bool tiny = h < 475, compact = h < 616;
    const int left = std::max(20, (w - 790) / 2), right = w - left, span = right - left;
    const int start = compact ? 58 : 132, end = h - 47, gap = tiny ? 3 : 6;
    const int pitch = std::clamp((end - start) / 9, 28, 80);
    const int row = pitch - gap;
    const bool hints = row >= 54;
    auto hot = [&](Target t, Box b) {
        regions.push_back({t, b});
        return hover == t || pressed == t || focus == t;
    };
    if (rail)
        g.text(tr(L"设置", L"Settings"), {22, 6, w - 392, 48}, 23, p.ink, true);
    else {
        if (hot({OpenGroup, home}, {18, 12, 79, 36}))
            g.round({18, 12, 79, 36}, 7, p.hover);
        g.arrow(31, 30, p.active, -1);
        g.text(tr(L"返回", L"Back"), {43, 12, 51, 36}, 14, p.active, true);
        g.fill({99, 20, 1, 20}, p.edge);
        g.text(tr(L"设置", L"Settings"), {116, 9, 190, 42}, 20, p.ink, true);
    }
    if (hot({CheckRelease}, {w - 362, 11, 149, 38}))
        g.round({w - 362, 11, 149, 38}, 7, p.hover);
    g.text(updateTitle(), {w - 362, 11, 149, 38}, 13,
           updateStatus == UpdateStatus::Unknown || updateStatus == UpdateStatus::Blocked ? p.alert
                                                                                          : p.active,
           updateStatus == UpdateStatus::Newer, DT_CENTER);
    if (hot({Problem}, {w - 207, 11, 187, 38}))
        g.round({w - 207, 11, 187, 38}, 7, p.hover);
    g.text(model.db.incomplete ? scanSummary() + L"  ›" : tr(L"关于与读取状态", L"About and scan status"),
           {w - 206, 11, 173, 38}, 13, model.db.incomplete ? p.alert : p.active, false, DT_RIGHT);
    if (!compact) {
        g.wash({left, 59, span, 67}, p.soft, blend(p.bg, p.soft, 38), 13);
        g.brand(left + 13, 72, 42);
        g.text(L"StartupTray", {left + 62, 66, 175, 32}, 20, p.ink, true);
        g.text(updateStatus != UpdateStatus::Idle ? updateSummary()
               : preview() ? tr(L"示例数据，退出演示后重置", L"Sample data resets on exit")
                           : tr(L"设置保存在当前 Windows 账户下", L"Saved locally for this Windows account"),
               {left + 63, 98, span - 220, 24}, 13, p.muted);
        g.round({right - 151, 77, 140, 32}, 15, p.soft);
        g.text(L"v0.9.13  RC 2", {right - 151, 77, 140, 32}, 13, p.active, true, DT_CENTER);
    }
    const auto& prefs = preferences.value;
    auto panel = [&](int index, const wchar_t* name, const wchar_t* hint) {
        int y = start + pitch * index, mid = y + row / 2;
        g.panel({left, y, span, row}, p, false, 10);
        constexpr Glyph icons[] = {Glyph::Web,  Glyph::Display, Glyph::Palette,  Glyph::Grid, Glyph::Layers,
                                   Glyph::Tray, Glyph::Bell,    Glyph::Keyboard, Glyph::Clock};
        const int pad = row > 36 ? 53 : 19;
        if (row > 36)
            symbol(g, icons[index], left + 26, mid, p.active);
        int textWidth = span - (index < 6 ? 331 : 210) - (pad - 19);
        g.text(name, {left + pad, mid - (hints ? 24 : 13), textWidth, 26}, tiny ? 14 : 15, p.ink, true);
        if (hints)
            g.text(hint, {left + pad, mid + 2, textWidth, 24}, 12, p.muted);
        return mid;
    };
    auto segmented = [&](Action act, int mid, int value, std::initializer_list<const wchar_t*> labels) {
        int n = int(labels.size()), base = right - 304, k = 0, size = 282 / n;
        int high = std::min(row - 2, 38);
        g.round({base, mid - high / 2, 288, high}, 8, p.bar);
        for (auto item : labels) {
            Box b{base + 3 + k * size, mid - high / 2 + 3, size, high - 6};
            Target t{act, k};
            bool over = hot(t, b);
            if (k == value || over)
                g.round(b, 6, k == value ? p.surface : p.hover);
            if (focus == t || k == value)
                g.round({b.x + size / 2 - 14, b.y + b.h - 2, 28, 2}, 1, p.active);
            g.text(item, b, 13, k == value ? p.active : p.muted, k == value, DT_CENTER);
            ++k;
        }
    };
    auto mid = panel(0, tr(L"界面语言", L"Language"),
                     tr(L"自动模式跟随 Windows 显示语言", L"Auto follows the Windows display language"));
    segmented(SetLanguage, mid, prefs.language, {tr(L"自动", L"Auto"), L"简体中文", L"English", L"繁體中文"});
    mid = panel(1, tr(L"外观", L"Appearance"),
                tr(L"选择面板和管理窗口的配色", L"Colors for the panel and manager"));
    segmented(SetTheme, mid, prefs.appearance,
              {tr(L"跟随系统", L"System"), tr(L"浅色", L"Light"), tr(L"深色", L"Dark")});
    mid = panel(2, tr(L"主题色", L"Accent"),
                tr(L"更改按钮、开关和选中项的配色", L"Applies to controls and selections"));
    segmented(ChooseAccent, mid, prefs.accent,
              {tr(L"蓝色", L"Blue"), tr(L"青绿", L"Jade"), tr(L"紫色", L"Violet")});
    mid = panel(3, tr(L"卡片间距", L"Card spacing"),
                tr(L"在分类首页显示更多应用", L"Fit more groups on the dashboard"));
    segmented(ChooseDensity, mid, int(prefs.compact), {tr(L"标准", L"Standard"), tr(L"紧凑", L"Compact")});
    mid = panel(4, tr(L"透明效果", L"Transparency"),
                tr(L"托盘轻微透明，标题栏效果取决于系统", L"Subtle tray transparency and system backdrop"));
    segmented(ChooseGlass, mid, int(prefs.glass), {tr(L"关闭", L"Off"), tr(L"开启", L"On")});
    mid = panel(5, tr(L"双击程序时打开", L"Open at launch"),
                tr(L"单击托盘图标始终打开快捷面板", L"Tray clicks always open the quick panel"));
    segmented(SetStartPanel, mid, prefs.openManager ? 1 : 0,
              {tr(L"快捷面板", L"Quick panel"), tr(L"详细管理", L"Manager")});
    mid = panel(6, tr(L"启动项变动提醒", L"Startup alerts"),
                tr(L"新增或重新开启自启动时通知我", L"Notify me of new or re-enabled startup entries"));
    int hitH = std::min(row, 36);
    Box sw{right - 81, mid - hitH / 2, 64, hitH};
    if (hot({AlertSwitch}, sw))
        g.round(sw, 8, p.hover);
    g.text(reminders ? tr(L"已开启", L"On") : tr(L"已关闭", L"Off"), {right - 170, mid - 14, 83, 28}, 13,
           reminders ? p.active : p.muted, false, DT_RIGHT);
    g.toggle(right - 70, mid - 11, reminders, p, p.surface);
    mid = panel(7, tr(L"全局快捷键", L"Global shortcut"),
                tr(L"在任意应用中唤起快捷面板", L"Open the quick panel from any app"));
    Box keys{right - 221, mid - hitH / 2, 205, hitH};
    bool highlight = hot({SetHotkey}, keys);
    g.round(keys, 7, highlight ? p.hover : p.soft);
    g.text(hotkey.name() + tr(L"    修改", L"    Edit"), keys, 13, hotkey.conflict ? p.alert : p.active, true,
           DT_CENTER);
    mid = panel(8, tr(L"操作历史与恢复", L"History and restore"),
                preview() ? tr(L"只在本次演示中保留记录", L"History is kept for this demo session only")
                : model.journal.failed
                    ? tr(L"备份暂不可用，已暂停启动项修改", L"Backup unavailable. Startup changes paused.")
                    : tr(L"本地加密保存最近 100 条启动项变更",
                         L"The last 100 startup changes are encrypted locally"));
    Box history{right - 169, mid - hitH / 2, 151, hitH};
    if (hot({HistoryPage}, history))
        g.round(history, 7, p.hover);
    g.text(tr(L"查看历史", L"View history"), {right - 168, mid - 17, 121, 34}, 13, p.active, true, DT_RIGHT);
    g.arrow(right - 29, mid, p.active);
    g.fill({0, h - 44, w, 44}, p.bar);
    g.fill({0, h - 44, w, 1}, p.edge);
    const bool problem = preferences.failed || preferences.backupFailed || alertError || fail;
    if (problem)
        hot({Problem}, {14, h - 43, w - 315, 41});
    Str caption =
        (preferences.failed || alertError)
            ? tr(L"设置未能读取，点此查看处理方法。", L"Unable to load settings. Click for details.")
        : !note.empty() ? note
        : preferences.backupFailed
            ? tr(L"设置已保存，备用副本未更新。", L"Settings saved. Backup is out of date.")
        : preferences.recovered ? tr(L"设置已从最近一次正常副本恢复，损坏文件已留存。",
                                     L"Recovered settings from a backup. Damaged file retained.")
        : compact && updateStatus != UpdateStatus::Idle ? updateSummary()
        : preview()
            ? tr(L"演示模式，退出后重置", L"Demo settings reset on exit")
            : tr(L"修改后自动保存。按 Esc 返回。", L"Changes are saved automatically. Press Esc to go back.");
    g.text(caption, {23, h - 44, w - 331, 44}, 12, problem ? p.alert : p.muted);
    auto tool = [&](Action action, int x, int size, const wchar_t* title) {
        Box b{x, h - 38, size, 32};
        const bool over = hot({action}, b);
        g.round(b, 8, over ? p.hover : p.surface);
        g.text(title, b, 13, action == ResetConfig ? p.alert : p.active, true, DT_CENTER);
    };
    tool(ExportConfig, w - 294, 80, tr(L"导出配置", L"Export"));
    tool(ImportConfig, w - 207, 80, tr(L"导入配置", L"Import"));
    tool(ResetConfig, w - 120, 102, tr(L"恢复默认", L"Reset defaults"));
}
} // namespace st
