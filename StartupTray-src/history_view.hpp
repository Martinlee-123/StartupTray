#pragma once
namespace st {
inline void Screen::paintScroll(Canvas& g, const Palette& p) {
    const int rh = rowH(), w = width;
    if (maxOffset() > 0) {
        const int s = scrollStart();
        int track = std::max(24, (overview() ? groupPage() : page * rh) - 6);
        scrollH = std::max(22, MulDiv(track, scrollPage(), maxOffset() + scrollPage()));
        scrollSpan = std::max(1, track - scrollH);
        scrollY = s + 3 + MulDiv(offset, scrollSpan, maxOffset());
        regions.push_back({{Scroll}, {w - 15, s, 15, track + 6}});
        g.round({w - 10, scrollY, 5, scrollH}, 3, hover.act == Scroll ? p.active : blend(p.muted, p.bg, 46));
    }
}
inline void Screen::drawHistory(Canvas& g, const Palette& p) {
    const int w = width, h = height;
    const auto& records = model.journal.records;
    int ready = int(std::count(availability.begin(), availability.end(), Recovery::Ready));
    auto area = [&](Target target, Box box) {
        regions.push_back({target, box});
        return focus == target || hover == target || pressed == target;
    };
    if (rail)
        g.text(tr(L"操作历史", L"History"), {22, 6, w - 392, 48}, 23, p.ink, true);
    else {
        if (area({OpenGroup, home}, {18, 12, 76, 36}))
            g.round({18, 12, 76, 36}, 7, p.hover);
        g.arrow(31, 30, p.active, -1);
        g.text(tr(L"返回", L"Back"), {43, 12, 48, 36}, 14, p.active, true);
        g.fill({99, 20, 1, 20}, p.edge);
        g.text(tr(L"操作历史", L"History"), {116, 9, 188, 42}, 20, p.ink, true);
    }
    if (area({Refresh}, {w - 60, 12, 40, 36}))
        g.round({w - 60, 12, 40, 36}, 7, p.hover);
    g.refresh(w - 40, 30, p.muted);
    g.text(tr(L"保留最近 100 条启动项变更", L"Last 100 startup changes"), {w - 360, 10, 290, 40}, 12, p.muted,
           false, DT_RIGHT);
    g.round({20, 58, 252, 39}, 8, p.bar);
    for (int i = 0; i < 2; ++i) {
        Box box{23 + i * 123, 61, 123, 33};
        bool hot = area({FilterHistory, i}, box);
        bool selected = i == int(justReady);
        if (selected || hot)
            g.round(box, 7, selected ? p.surface : p.hover);
        Str text = i ? tr(L"可恢复  ", L"Restorable  ") + to_wstring(ready)
                     : tr(L"全部记录  ", L"All changes  ") + to_wstring(records.size());
        g.text(text, box, 13, selected ? p.active : p.ink, selected, DT_CENTER);
        if (selected || focus == Target{FilterHistory, i})
            g.round({box.x + 40, box.y + 30, 43, 2}, 1, p.active);
    }
    g.text(tr(L"恢复前会再次核对应用和当前状态", L"The app and its state are checked before restoring"),
           {280, 58, w - 305, 39}, 12, p.muted, false, DT_RIGHT);
    if (rows.empty()) {
        int y = top() + std::max(0, (h - top() - bottom() - 88) / 2);
        g.round({w / 2 - 21, y, 42, 42}, 21, p.soft);
        g.refresh(w / 2, y + 21, p.active);
        g.text(model.journal.failed ? tr(L"备份文件暂时无法读取", L"Backup unavailable")
               : justReady          ? tr(L"暂无可恢复的记录", L"No changes to restore")
                                    : tr(L"还没有启动项变更", L"No changes yet"),
               {20, y + 48, w - 40, 28}, 16, p.ink, true, DT_CENTER);
        g.text(model.journal.failed ? tr(L"点击下方提示查看原因，原文件已保留。",
                                         L"Click below for details. The original file has been kept.")
               : justReady          ? tr(L"可切换到全部记录查看详情。", L"Switch to All changes for details.")
                                    : tr(L"通过本工具修改开关或添加启动项后，记录会出现在这里。",
                                         L"Change a switch or add an app to see its history here."),
               {20, y + 78, w - 40, 25}, 12, p.muted, false, DT_CENTER);
    }
    for (int j = 0; j < page && j + offset < int(rows.size()); ++j) {
        int index = rows[j + offset], y = top() + j * rowH(), mid = y + 35;
        const auto& r = records[index];
        const auto status = availability[index];
        bool ok = status == Recovery::Ready;
        bool hot = area({HistoryInfo, index}, {20, y, w - 40, 70});
        g.round({20, y, w - 40, 70}, 10, hot ? p.active : p.edge);
        g.round({21, y + 1, w - 42, 68}, 9, p.surface);
        auto* e = model.db.find(r.id());
        HICON icon = e && status != Recovery::Changed ? cache.get(*e, model.demo).icon : nullptr;
        if (icon)
            g.icon(icon, 36, mid - 16, 32);
        else {
            g.round({36, mid - 16, 32, 32}, 9, p.soft);
            g.text(r.title.substr(0, 1), {36, mid - 16, 32, 32}, 16, p.active, true, DT_CENTER);
        }
        int div = w * 44 / 100;
        g.text(r.title, {82, mid - 26, div - 88, 28}, 15, p.ink, true);
        g.text(cardSource(r.src), {82, mid + 2, div - 88, 23}, 12, p.muted);
        Str action = r.description();
        if (r.pending)
            action = tr(L"待核对  ·  ", L"Check  ·  ") + action;
        g.text(action, {div, mid - 26, w - div - 155, 28}, 13, r.pending ? p.alert : p.ink, true);
        g.text(r.stamp(), {div, mid + 2, w - div - 155, 23}, 12, p.muted);
        Box control{w - 142, mid - 18, 105, 36};
        if (ok) {
            bool on = area({RestoreItem, index}, control);
            g.round(control, 7, on ? p.active : p.soft);
            g.text(recoveryLabel(status, r), control, 13, on ? p.accentText : p.active, true, DT_CENTER);
        } else
            g.text(recoveryLabel(status, r), control, 13, p.muted, false, DT_CENTER);
    }
    g.fill({0, h - 44, w, 44}, p.bar);
    g.fill({0, h - 44, w, 1}, p.edge);
    bool problem = model.journal.failed || fail;
    if (problem)
        area({Problem}, {16, h - 42, w - 32, 40});
    Str caption = model.journal.failed ? tr(L"备份不可用，已暂停修改启动项。点击查看详情。",
                                            L"Startup changes are paused. Click for backup details.")
                  : !note.empty()      ? note
                  : preview()
                      ? tr(L"仅记录本次演示的操作，关闭后清空。", L"Demo changes are discarded on exit.")
                      : tr(L"仅记录本工具的启动项操作，点记录可查看详情。",
                           L"Only changes made in StartupTray are shown. Select a row for details.");
    g.text(caption, {22, h - 44, w - 44, 44}, 12, problem ? p.alert : p.muted);
}
} // namespace st
