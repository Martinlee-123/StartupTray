#pragma once
namespace st {
// Work in the same logical coordinates as the live cards. The rail uses negative X.
inline void Screen::drawTour(Canvas& g, const Palette& p) {
    auto find = [&](Action action, int id = -100) -> Box {
        for (const auto& r : regions) {
            if (r.t.act != action || (id != -100 && r.t.i != id))
                continue;
            if ((action == Modify || action == PinIt) && r.t.lane >= 0)
                continue;
            if (action == Modify && delays.get(model.db.entries[r.t.i].id()))
                continue;
            if (action == Fold && r.rect.h < 24)
                continue;
            return r.rect;
        }
        return {};
    };
    Box anchor{};
    const wchar_t *title = nullptr, *line1 = nullptr, *line2 = nullptr;
    Glyph icon = Glyph::Power;
    auto explain = [&](Box b, Glyph type, const wchar_t* heading, const wchar_t* a, const wchar_t* desc) {
        anchor = b;
        icon = type;
        title = heading;
        line1 = a;
        line2 = desc;
    };
    switch (tourStep) {
    case 0:
        if (auto b = find(Modify); b.w)
            explain(b, Glyph::Power, tr(L"控制开机自启动", L"Choose what starts"),
                    tr(L"点击开关，决定应用下次登录时是否启动。",
                       L"Switch an app on or off for your next sign-in."),
                    tr(L"引导中点击虚线框只会前进，不会改设置。",
                       L"During the tour, clicking the box only moves on."));
        else
            explain(find(OpenGroup, allApps), Glyph::Grid, tr(L"从全部应用开始", L"Find startup apps"),
                    tr(L"在这里查看启动项，按开启或关闭筛选。", L"Browse apps and filter by startup status."),
                    tr(L"引导中点击虚线框只会前进，不会改设置。",
                       L"During the tour, clicking the box only moves on."));
        break;
    case 1:
        if (auto b = find(PinIt); b.w)
            explain(
                b, Glyph::Tray, tr(L"把常用应用放到手边", L"Keep favorites close"),
                tr(L"点卡片右上角的图钉，固定或取消固定。", L"Use the pin to add or remove a favorite."),
                tr(L"固定后，在托盘快捷面板就能找到它。", L"Pinned apps appear in the tray's quick panel."));
        else
            explain({20, top(), width - 40, rowH() - 10}, Glyph::Tray,
                    tr(L"这里显示常用应用", L"Your pinned apps"),
                    tr(L"在全部应用里，点卡片右上角的图钉。", L"Open All apps and select the pin on a card."),
                    tr(L"固定的应用会出现在这里和托盘快捷面板。",
                       L"Favorites appear here and in the quick panel."));
        break;
    case 2:
        if (auto b = find(Fold); b.w)
            explain(b, Glyph::Folder, tr(L"展开分类，整理应用", L"Organize your apps"),
                    tr(L"点分类标题展开或收起，右键可以改名。",
                       L"Click a group to expand it. Right-click to rename."),
                    tr(L"拖动组内卡片可以排序，也能移到别的分类。",
                       L"Drag cards to reorder them or change groups."));
        else
            explain(find(NewCategory), Glyph::Folder, tr(L"新建分类", L"Create a group"),
                    tr(L"给分类起个名字，例如「上课」或「工作」。", L"Name a group, such as Study or Work."),
                    tr(L"有应用后，拖动卡片就能放进分类。", L"Once apps are available, drag cards into it."));
        break;
    case 3:
        explain(searchBox(), Glyph::Grid, tr(L"快速找到应用", L"Find an app quickly"),
                tr(L"输入应用名称、分类或路径，查看匹配结果。", L"Search by app name, category or path."),
                tr(L"按 Ctrl + F 搜索。试试 wx，或用空格组合关键词。",
                   L"Press Ctrl + F to search. Clear it to return."));
        break;
    case 4:
        explain(find(HistoryPage), Glyph::Clock, tr(L"改错了，来这里查看", L"Review a change"),
                tr(L"操作历史会记录你在这里做过的修改。", L"History lists changes made in StartupTray."),
                tr(L"按 Ctrl + H 查看哪些操作仍可恢复。", L"Press Ctrl + H to see what can be restored."));
        break;
    default:
        explain(
            find(Back), Glyph::Tray, tr(L"随时打开快捷面板", L"Open the quick panel"),
            tr(L"点这里，快速调整常用应用的开关。", L"Open this panel to manage your favorites."),
            tr(L"以后按 F1，或在「使用指南」里重看引导。", L"Press F1 or open Guide to replay the tour."));
        break;
    }
    // Keep the cutout aligned after a resize or a change in the list of available apps.
    if (anchor.w <= 0 || anchor.h <= 0)
        explain(searchBox(), Glyph::Grid, tr(L"搜索应用", L"Search apps"),
                tr(L"可搜名称、路径或首字母，例如 wx 找微信。",
                   L"Try names, paths or initials like wx for 微信."),
                tr(L"随时按 F1 可以重新开始引导。", L"Press F1 to restart the tour."));
    const int edge = -rail, pad = 5;
    const int ax = std::max(edge + 4, anchor.x - pad), ay = std::max(4, anchor.y - pad);
    const int ar = std::min(width - 4, anchor.x + anchor.w + pad),
              ab = std::min(height - 4, anchor.y + anchor.h + pad);
    spotlight = {ax, ay, ar - ax, ab - ay};
    const int bw = std::min(364, clientW - 24), bh = 171, gap = 17;
    const int cx = (ax + ar) / 2, cy = (ay + ab) / 2;
    enum Side { Left, Right, Top, Bottom };
    Side side = Bottom;
    if (anchor.w < 220 && ar + gap + bw <= width - 10)
        side = Right;
    else if (anchor.w < 220 && ax - gap - bw >= edge + 10)
        side = Left;
    else if (ab + gap + bh <= height - 10)
        side = Bottom;
    else if (ay - gap - bh >= 10)
        side = Top;
    else {
        // Short windows can fit a side tip beside the label of a full-width row.
        if (anchor.w > 220 && ax + 152 + gap + bw < width - 10) {
            spotlight.w = 152;
            side = Right;
        } else
            side = cy < height / 2 ? Bottom : Top;
    }
    int tx = side == Right ? ax + spotlight.w + gap : side == Left ? ax - gap - bw : cx - bw / 2;
    int ty = side == Bottom ? ab + gap : side == Top ? ay - gap - bh : cy - bh / 2;
    tx = std::clamp(tx, edge + 10, std::max(edge + 10, width - bw - 10));
    ty = std::clamp(ty, 10, std::max(10, height - bh - 10));
    tipBox = {tx, ty, bw, bh};
    {
        using namespace Gdiplus;
        Graphics layer(g.dc);
        layer.SetSmoothingMode(SmoothingModeAntiAlias);
        GraphicsPath shade(FillModeAlternate);
        shade.AddRectangle(RectF(-1, -1, g.f(clientW + 3), g.f(height + 3)));
        float x = g.f(ax + rail), y = g.f(ay), w = g.f(spotlight.w), h = g.f(spotlight.h), d = g.f(24);
        shade.StartFigure();
        shade.AddArc(x, y, d, d, 180, 90);
        shade.AddArc(x + w - d, y, d, d, 270, 90);
        shade.AddArc(x + w - d, y + h - d, d, d, 0, 90);
        shade.AddArc(x, y + h - d, d, d, 90, 90);
        shade.CloseFigure();
        SolidBrush dim(Color(dark ? 153 : 122, 8, 16, 36));
        layer.FillPath(&dim, &shade);
        for (int i = 6; i >= 1; i--) {
            REAL x1 = g.f(tx + rail - i), y1 = g.f(ty + 3 - i), x2 = g.f(tx + rail + bw + i),
                 y2 = g.f(ty + bh + 3 + i), r = g.f(32 + 2 * i);
            GraphicsPath path;
            path.AddArc(x1, y1, r, r, 180, 90);
            path.AddArc(x2 - r, y1, r, r, 270, 90);
            path.AddArc(x2 - r, y2 - r, r, r, 0, 90);
            path.AddArc(x1, y2 - r, r, r, 90, 90);
            path.CloseFigure();
            SolidBrush shadow(Color(3 + (6 - i) * 2, 0, 6, 28));
            layer.FillPath(&shadow, &path);
        }
        SolidBrush fill(Canvas::col(p.surface));
        PointF pts[3];
        if (side == Left || side == Right) {
            int ex = side == Right ? tx : tx + bw, ey = std::clamp(cy, ty + 26, ty + bh - 26);
            int dir = side == Right ? 1 : -1;
            pts[0] = {g.f(rail + ex + dir), g.f(ey - 10)};
            pts[1] = {g.f(rail + ex - dir * 11), g.f(ey)};
            pts[2] = {g.f(rail + ex + dir), g.f(ey + 10)};
        } else {
            int ex = std::clamp(cx, tx + 26, tx + bw - 26), ey = side == Top ? ty + bh : ty;
            int dir = side == Top ? -1 : 1;
            pts[0] = {g.f(rail + ex - 10), g.f(ey + dir)};
            pts[1] = {g.f(rail + ex), g.f(ey - dir * 11)};
            pts[2] = {g.f(rail + ex + 10), g.f(ey + dir)};
        }
        layer.FillPolygon(&fill, pts, 3);
    }
    g.stroke(spotlight, p.surface, 12, 5.2f);
    g.stroke(spotlight, p.active, 12, 2.3f, true);
    g.round(tipBox, 16, p.surface);
    g.round({tx + 18, ty + 16, 34, 34}, 10, p.soft);
    symbol(g, icon, tx + 35, ty + 33, p.active);
    g.text(title, {tx + 62, ty + 14, bw - 140, 36}, 17, p.ink, true);
    g.text(to_wstring(tourStep + 1) + L" / " + to_wstring(tourCount), {tx + bw - 75, ty + 15, 55, 34}, 13,
           p.muted, true, DT_RIGHT);
    auto line = [&](const wchar_t* s, int y) {
        int size = 14;
        while (size > 11 && !g.fits(s, bw - 40, size))
            --size;
        g.text(s, {tx + 20, y, bw - 40, 23}, size, p.ink);
    };
    line(line1, ty + 57);
    line(line2, ty + 80);
    for (int i = 0; i < tourCount; i++) {
        int x = tx + 20 + (bw - 36) * i / tourCount;
        g.round({x, ty + 112, (bw - 36) / tourCount - 4, 3}, 2, i <= tourStep ? p.active : p.bar);
    }
    // Only the tour controls can be hit. Never route a click to the switch underneath.
    regions.clear();
    control({TourSpot}, spotlight);
    auto btn = [&](Action action, int x, int w, const wchar_t* name, bool primary = false) {
        Box rect{x, ty + 125, w, 34};
        bool hot = control({action}, rect);
        if (primary || hot)
            g.round(rect, 9, primary ? (hot ? blend(p.active, p.ink, 14) : p.active) : p.soft);
        g.text(name, rect, 13, primary ? p.accentText : hot ? p.active : p.muted, true, DT_CENTER);
        if (focus == Target{action})
            g.stroke({x - 2, rect.y - 2, w + 4, 38}, p.active, 10, 1.3f);
    };
    btn(TourSkip, tx + 9, 68, tr(L"跳过", L"Skip"));
    if (tourStep)
        btn(TourBack, tx + bw - 198, 80, tr(L"上一步", L"Back"));
    btn(TourNext, tx + bw - 112, 94,
        tourStep + 1 == tourCount ? tr(L"完成", L"Finish") : tr(L"下一步  →", L"Next  →"), true);
}
} // namespace st
