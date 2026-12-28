#pragma once
#include "symbols.hpp"
namespace st {
inline void Screen::drawRail(Canvas& g, const Palette& p) {
    const int x = -rail, h = height;
    g.fill({x, 0, rail, h + 2}, p.surface);
    g.fill({-1, 0, 1, h + 2}, p.edge);
    g.brand(x + 15, 20, 34);
    g.text(L"StartupTray", {x + 56, 14, rail - 59, 27}, rail < 190 ? 15 : 17, p.ink, true);
    g.text(L"v0.9.13   RC 2", {x + 57, 38, rail - 62, 19}, 12, p.muted);
    const int pitch = std::clamp((h - (h >= 573 ? 226 : 152)) / 12, 28, 47);
    const bool spacious = h >= 573;
    int y = spacious ? 82 : 69;
    auto sectionLabel = [&](const wchar_t* label) {
        if (spacious) {
            g.text(label, {x + 24, y - 5, rail - 40, 24}, 12, p.muted, true);
            y += 26;
        }
    };
    auto link = [&](Target t, Glyph icon, const wchar_t* label, bool selected = false) {
        Box b{x + 12, y, rail - 24, pitch - 4};
        int mid = b.y + b.h / 2;
        bool hot = control(t, b);
        if (selected || hot)
            g.round(b, 10, selected ? p.soft : p.hover);
        if (selected)
            g.round({b.x, mid - 9, 3, 18}, 2, p.active);
        if (focus == t)
            g.stroke(b, p.active, 10, 1.1f);
        symbol(g, icon, x + 35, mid, selected ? p.active : p.muted);
        g.text(label, {x + 56, b.y, rail - 70, b.h}, 14, selected ? p.active : p.ink, selected);
        y += pitch;
    };
    auto deskLink = [&](int page, Glyph icon, const wchar_t* name) {
        link({Desk, page == ProfilesTab ? -1 : page}, icon, name,
             workspace() && (tab == page || (tab == SourcesTab && page == AlertsTab)));
    };
    sectionLabel(tr(L"管理", L"Manage"));
    link({OpenGroup, home}, Glyph::Home, tr(L"启动概览", L"Overview"), overview());
    link({OpenGroup, allApps}, Glyph::Grid, tr(L"全部应用", L"All apps"), !overview() && !specialPage());
    deskLink(ProfilesTab, Glyph::Layers, tr(L"场景切换", L"Profiles"));
    y += spacious ? 14 : 5;
    sectionLabel(tr(L"工具", L"Tools"));
    deskLink(HealthTab, Glyph::Pulse, tr(L"启动体检", L"Health"));
    deskLink(DelayTab, Glyph::Delay, tr(L"延迟启动", L"Delay"));
    deskLink(TrendTab, Glyph::Trend, tr(L"变更趋势", L"Trends"));
    deskLink(AlertsTab, Glyph::Bell, tr(L"通知中心", L"Notifications"));
    if (!unread.empty() || partial() || updateStatus == UpdateStatus::Newer)
        g.round({x + rail - 27, y - pitch / 2 - 6, 8, 8}, 4, p.alert);
    deskLink(LogTab, Glyph::Timeline, tr(L"时间线", L"Timeline"));
    link({HistoryPage}, Glyph::Clock, tr(L"操作历史", L"History"), showingHistory());
    y = h - 3 * pitch - 66;
    g.fill({x + 20, y - 9, rail - 40, 1}, p.edge);
    link({Back}, Glyph::Tray, tr(L"快捷面板", L"Quick panel"));
    deskLink(GuideTab, Glyph::Guide, tr(L"使用指南", L"Guide"));
    link({SettingsPage}, Glyph::Options, tr(L"设置", L"Settings"), showingSettings());
    g.round({x + 14, h - 54, rail - 28, 38}, 11, p.bar);
    for (int i = 0; i < 2; i++) {
        Box b{x + 17 + (rail - 34) * i / 2, h - 51, (rail - 34) / 2, 32};
        bool chosen = simple == (i == 0);
        bool hot = control({ChooseView, 1 - i}, b);
        if (chosen || hot)
            g.round(b, 8, chosen ? p.surface : p.hover);
        if (focus == Target{ChooseView, 1 - i})
            g.stroke(b, p.active, 8);
        g.text(i ? tr(L"专业", L"Pro") : tr(L"简洁", L"Simple"), b, 13, chosen ? p.active : p.muted, chosen,
               DT_CENTER);
    }
}
inline void Screen::drawHeader(Canvas& g, const Palette& p) {
    const int w = width;
    const bool wide = overview() && rail;
    auto button = [&](Target t, Box b, const Str& label, bool primary = false) {
        bool hot = control(t, b);
        if (primary)
            g.round(b, 10, hot ? blend(p.active, p.ink, 15) : p.active);
        else
            g.panel(b, p, hot, 10);
        g.text(label, b, 13, primary ? p.accentText : p.ink, true, DT_CENTER);
        if (focus == t)
            g.stroke(b, p.active, 10);
    };
    auto link = [&](Target t, Box b, const Str& label, COLORREF color) {
        if (control(t, b))
            g.round(b, 8, p.hover);
        g.text(label, b, 13, color, true, DT_CENTER);
    };
    if (overview()) {
        if (!rail)
            g.brand(20, 12, 31);
        g.text(tr(L"启动概览", L"Overview"), {rail ? 22 : 61, rail ? 11 : 4, 149, 47}, rail ? 24 : 20, p.ink,
               true);
    } else {
        Box back{17, 9, 38, 38};
        if (control({OpenGroup, home}, back))
            g.round(back, 9, p.hover);
        g.arrow(34, 28, p.active, -1);
        g.text(query.empty() ? model.labelFor(section) : tr(L"搜索结果", L"Search results"),
               {63, 6, std::min(180, w - 456), 42}, 20, p.ink, true);
    }
    auto search = searchBox();
    g.panel(search, p, false, 10);
    if (query.empty() && (!edit || GetFocus() != edit))
        g.text(tr(L"应用、拼音首字母或路径", L"Apps, initials or paths"),
               {search.x + 36, search.y, search.w - 42, 38}, 14, p.muted);
    if (edit && GetFocus() == edit)
        g.round({search.x + 5, search.y + 37, search.w - 10, 2}, 1, p.active);
    g.search(search.x + 18, search.y + 19, p.muted);
    if (!query.empty()) {
        int x = search.x + search.w - 17, y = search.y + 19;
        if (control({Clear}, {x - 13, y - 14, 26, 28}))
            g.round({x - 12, y - 12, 24, 24}, 7, p.hover);
        g.line(x - 4, y - 4, x + 4, y + 4, p.muted);
        g.line(x - 4, y + 4, x + 4, y - 4, p.muted);
    }
    const int cy = wide ? 35 : 28;
    auto tool = [&](Action a, int x) {
        Box b{x - 17, cy - 17, 34, 34};
        if (control({a}, b))
            g.round(b, 8, p.hover);
        if (a == Refresh)
            g.refresh(x, cy, p.muted);
        else if (a == SettingsPage)
            symbol(g, Glyph::Options, x, cy, p.muted);
        else
            for (int k = -1; k <= 1; k++)
                g.round({x - 2 + k * 6, cy - 2, 4, 4}, 2, p.ink);
    };
    tool(Tools, w - 35);
    tool(Refresh, w - (wide ? 77 : 111));
    if (!wide) {
        tool(SettingsPage, w - 73);
        button({Back}, {w - 229, 11, 96, 34}, tr(L"快捷面板", L"Quick panel"));
        if (!overview() && unread.empty() && !partial())
            g.text(to_wstring(rows.size()) + tr(L" 个结果", L" results"), {246, 8, w - 490, 40}, 13, p.muted,
                   false, DT_RIGHT);
    }
    const Box add = wide ? Box{w - 207, 16, 104, 39} : Box{w - 108, 56, 88, 39};
    if (preview()) {
        g.round(add, 10, p.soft);
        g.text(tr(L"演示模式", L"Demo"), add, 13, p.active, true, DT_CENTER);
    } else
        button({Choose}, add, wide ? tr(L"＋ 添加应用", L"+ Add app") : tr(L"＋ 添加", L"+ Add"), true);
    if (!overview()) {
        int fx = search.w + 29;
        g.round({fx, 56, 228, 39}, 10, p.bar);
        const wchar_t* names[] = {tr(L"全部", L"All"), tr(L"开启", L"On"), tr(L"关闭", L"Off"),
                                  tr(L"常用", L"Pins")};
        for (int k = 0; k < 4; k++) {
            Box b{fx + 3 + k * 56, 59, 54, 33};
            bool selected = int(model.filter) == k, hot = control({Filter, k}, b);
            if (selected || hot)
                g.round(b, 8, selected ? p.surface : p.hover);
            g.text(names[k], b, 13, selected ? p.active : p.muted, selected, DT_CENTER);
        }
    } else if (!rail) {
        button({Desk}, {w - 319, 56, 94, 39}, tr(L"工具箱", L"Toolbox"));
        button({OpenGroup, allApps}, {w - 215, 56, 97, 39}, tr(L"全部应用", L"All apps"));
    }
    const Str newLabel = tr(L"新增 ", L"New ") + to_wstring(unread.size()) + tr(L" 项", L"");
    if (!hasBand()) {
        int right = wide ? search.x - 6 : w - 236;
        if (!unread.empty()) {
            link({ReviewNew}, {right - 82, cy - 16, 82, 32}, newLabel, p.active);
            right -= 84;
        }
        if (partial()) {
            bool shortHint = right < 222;
            int size = shortHint ? 30 : 65;
            link({Problem}, {right - size, cy - 16, size, 32},
                 shortHint             ? L"!"
                 : model.db.incomplete ? L"! " + sourceFraction()
                                       : tr(L"! 提示", L"! Check"),
                 p.alert);
        }
    }
    if (!overview())
        return;
    if (hasBand()) {
        int total = int(model.db.entries.size()), on = 0, off = 0;
        for (const auto& e : model.db.entries)
            if (e.state.known()) {
                if (e.state.enabled())
                    ++on;
                else
                    ++off;
            }
        int unknown = total - on - off;
        Box band{20, 71, w - 40, 88};
        g.wash(band, blend(p.soft, p.active, 6), blend(p.surface, p.soft, 53), 16);
        int cx = 73, cyRing = 115;
        auto track = blend(p.active, p.surface, 75);
        g.arc(cx, cyRing, 26, 0, 360, track, 6);
        if (total) {
            g.arc(cx, cyRing, 26, -90, 360.f * on / total, p.active, 6);
            if (unknown)
                g.arc(cx, cyRing, 26, -90.f + 360.f * (total - unknown) / total, 360.f * unknown / total,
                      p.alert, 6);
        }
        symbol(g, Glyph::Power, cx, cyRing, p.active);
        const wchar_t* labels[] = {tr(L"全部应用", L"All apps"), tr(L"已开启", L"Enabled"),
                                   tr(L"已关闭", L"Disabled")};
        const int values[] = {total, on, off};
        int span = std::min(174, (w - 305) / 3);
        for (int i = 0; i < 3; i++) {
            int x = 118 + span * i;
            Box b{x, 81, span - 6, 68};
            if (control({ShowFiltered, i}, b))
                g.round(b, 11, blend(p.surface, p.soft, 20));
            if (i)
                g.fill({x - 4, 94, 1, 42}, blend(p.active, p.surface, 82));
            g.text(to_wstring(values[i]), {x, 84, b.w, 35}, 26, i == 1 ? p.active : p.ink, true, DT_CENTER);
            g.text(labels[i], {x, 119, b.w, 24}, 13, p.muted, false, DT_CENTER);
        }
        int bx = w - 178;
        bool alert = partial() || unknown;
        Box b{bx, 96, 136, 38};
        Target main = unread.empty() ? Target{Desk, HealthTab} : Target{ReviewNew};
        if (alert) {
            link(model.db.incomplete ? Target{Desk, SourcesTab} : Target{Problem}, {bx - 5, 81, 146, 26},
                 model.db.incomplete ? scanSummary()
                 : unknown           ? tr(L"状态未知  ", L"Unknown  ") + to_wstring(unknown)
                                     : tr(L"查看读取提示", L"Scan status"),
                 p.alert);
            b.y = 109;
        }
        bool hot = control(main, b);
        g.round(b, 10, hot ? p.hover : p.surface);
        symbol(g, unread.empty() ? Glyph::Pulse : Glyph::Bell, bx + 21, b.y + 19, p.active);
        g.text(unread.empty() ? tr(L"启动体检", L"Health") : newLabel, {bx + 34, b.y, 78, 38}, 13, p.active,
               true, DT_CENTER);
        g.arrow(bx + 117, b.y + 19, p.active);
    }
    const int ty = top() - (rail ? 36 : 30);
    g.text(tr(L"常用应用", L"Pinned"), {22, ty, 106, 27}, 16, p.ink, true);
    if (firstUse)
        link({Desk, GuideTab}, {118, ty, 132, 27}, tr(L"查看快速入门  →", L"Quick guide  →"), p.active);
    else if (!rail && w >= 700)
        link({Desk, LogTab}, {132, ty, 132, 27}, tr(L"时间线  ·  Ctrl+L", L"Timeline  ·  Ctrl+L"), p.active);
    if (!model.db.entries.empty())
        link({PreviewMinimal}, {w - (pinCount > 4 ? 290 : 149), ty, 129, 27},
             tr(L"精简启动项  →", L"Preview minimal  →"), p.active);
    if (pinCount > 4)
        link({AllPins}, {w - 149, ty, 129, 27},
             tr(L"查看常用 (", L"All pins (") + to_wstring(pinCount) + L")  ›", p.active);
    const int gy = top() + rowH(), gh = groupTop() - gy;
    g.text(tr(L"应用分类", L"Categories"), {22, gy, 110, gh}, 16, p.ink, true);
    if (hover.act == Fold && w >= 710)
        g.text(tr(L"右键可管理分类", L"Right-click to manage"), {136, gy, 188, gh}, 12, p.muted);
    if (!rail)
        link({HistoryPage}, {w - 315, gy, 90, gh}, tr(L"操作历史", L"History"), p.active);
    link({NewCategory}, {w - 218, gy, 100, gh}, tr(L"＋ 新建分类", L"+ Category"), p.active);
    if (!model.db.entries.empty())
        link({FoldAll}, {w - 112, gy, 92, gh},
             anyOpen() ? tr(L"全部收起", L"Collapse all") : tr(L"全部展开", L"Expand all"), p.muted);
}
} // namespace st
#include "app_cards.hpp"
