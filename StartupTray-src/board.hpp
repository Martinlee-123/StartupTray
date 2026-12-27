#pragma once
namespace st {
inline int Screen::groupY(int k) const {
    int y = 0;
    for (int j = 0; j < k; ++j) {
        if (!showGroup(j))
            continue;
        y += groupStep();
        if (opened[j] || motionGroup == j) {
            double portion = motionGroup == j ? (motionOpen ? progress() : 1 - progress()) : 1;
            y += int(portion * itemStep() * ((int(groups[j].size()) + 3) / 4));
        }
    }
    return y;
}
inline Box Screen::groupCard(int k, int j) const {
    Box box = card(j % 4);
    box.y = groupTop() + groupY(k) - offset + groupStep() + j / 4 * itemStep();
    box.h = itemStep() - 8;
    return box;
}
inline void Screen::drawGroups(Canvas& g, const Palette& p) {
    const int start = groupTop(), end = groupBottom();
    if (end <= start)
        return;
    const int w = width;
    int saved = SaveDC(g.dc);
    IntersectClipRect(g.dc, px(rail), px(start), px(rail + w), px(end));
    int drawEnd = end;
    auto add = [&](Target a, Box r) {
        int bottom = std::min(drawEnd, r.y + r.h);
        r.y = std::max(start, r.y);
        r.h = bottom - r.y;
        if (r.h > 0)
            regions.push_back({a, r});
    };
    if (model.db.entries.empty() && pendingGroup < 0)
        g.text(tr(L"未读取到启动项", L"No startup apps found"), {20, start, w - 40, 42}, 14, p.muted, false,
               DT_CENTER);
    for (int k = 0; k < CategoryCount; k++) {
        auto& members = groups[k];
        if (!showGroup(k))
            continue;
        const int y = start + groupY(k) - offset;
        if (y >= end)
            break;
        if (y + groupStep() > start) {
            Box header{20, y, w - 40, groupStep() - 7};
            Target a{Fold, k};
            add(a, header);
            bool hot = hover == a || focus == a;
            int mid = y + header.h / 2;
            g.panel(header, p, hot, 11);
            int size = std::min(34, header.h - 6);
            auto color = categoryTone(k, dark);
            g.round({49 - size / 2, mid - size / 2, size, size}, 9, blend(p.surface, color, dark ? 18 : 11));
            symbol(g, categoryGlyph(k), 49, mid, color);
            const auto label = model.labelFor(k);
            int sx = g.fits(label, 90, 14) ? 178 : std::min(338, 85 + int(label.size()) * 15);
            g.text(label, {78, mid - 13, sx - 89, 26}, 14, p.ink, true);
            if (!opened[k] || members.empty()) {
                Str sample = members.empty() ? tr(L"拖动应用到这里", L"Drop apps here") : L"";
                for (size_t j = 0; j < members.size() && j < 3; ++j) {
                    Str name = friendlyName(model.db.entries[members[j]]);
                    Str candidate = sample.empty() ? name : sample + L"  ·  " + name;
                    if (!sample.empty() && !g.fits(candidate, w - sx - 118, 12))
                        break;
                    sample = candidate;
                }
                g.text(sample, {sx, mid - 12, w - sx - 118, 24}, 12, p.muted);
            }
            g.text(to_wstring(members.size()) + tr(L" 项", L""), {w - 113, mid - 12, 52, 24}, 13, p.muted,
                   false, DT_RIGHT);
            if (opened[k]) {
                g.line(w - 44, mid - 2, w - 40, mid + 2, p.active, 1.8f);
                g.line(w - 40, mid + 2, w - 36, mid - 2, p.active, 1.8f);
            } else
                g.arrow(w - 40, mid, p.muted);
        }
        if (!opened[k] && motionGroup != k)
            continue;
        int clip = 0;
        if (motionGroup == k) {
            clip = SaveDC(g.dc);
            int bound = groupTop() + groupY(k + 1) - offset;
            drawEnd = std::min(end, bound);
            IntersectClipRect(g.dc, px(rail), px(y + groupStep()), px(rail + w), px(bound));
        }
        // Jump straight to the first visible row. All four cards use the same frame clock.
        const int cardsY = y + groupStep(), pitch = itemStep();
        const int firstRow = std::max(0, start - cardsY) / pitch;
        for (int j = firstRow * 4; j < int(members.size()); ++j) {
            Box c = card(j % 4);
            c.y = cardsY + j / 4 * pitch;
            c.h = pitch - 8;
            if (c.y >= drawEnd)
                break;
            if (c.y + c.h <= start)
                continue;
            int idx = members[j], right = c.x + c.w, footer = c.y + c.h - 21;
            const Entry& e = model.db.entries[idx];
            const bool pinned = model.pins.has(e);
            bool hot = (hover.lane == k && hover.i == idx) || (focus.lane == k && focus.i == idx);
            // Never expose an action on the moving edge of an accordion.
            const bool clickable = motionGroup < 0 || (c.y >= start && c.y + c.h <= drawEnd);
            if (clickable)
                add({Info, idx, k}, c);
            g.panel(c, p, hot, 12);
            int pad = c.w < 180 ? 9 : 13, size = c.w < 180 ? 24 : 28;
            appImage(g, p, idx, c.x + pad, c.y + 24 - size / 2, size);
            int tx = c.x + pad + size + 8;
            g.text(friendlyName(e), {tx, c.y + 8, right - tx - 35, 32}, c.w < 180 ? 12 : 13, p.ink, true);
            Target pin{PinIt, idx, k};
            if (clickable)
                add(pin, {right - 36, c.y + 4, 34, 36});
            if (pinned || focus == pin || hover == pin)
                g.round({right - 32, c.y + 9, 26, 26}, 8, pinned ? p.soft : p.hover);
            g.pin(right - 19, c.y + 22, pinned ? p.active : p.muted, pinned);
            if (simple) {
                const auto state = e.state.known()
                                       ? (e.state.enabled() ? tr(L"已开启", L"On") : tr(L"已关闭", L"Off"))
                                       : tr(L"未知", L"N/A");
                g.text(state, {c.x + pad, footer - 12, c.w - 2 * pad - 45, 24}, 12, p.muted);
            } else
                g.text(cardSource(e.src), {c.x + pad, footer - 12, c.w - 2 * pad - 45, 24}, 12, p.muted);
            if (e.writable()) {
                if (clickable)
                    add({Modify, idx, k}, {right - 65, footer - 17, 62, 34});
                drawToggle(g, right - pad - 42, footer - 11, e, p, p.surface);
            } else
                g.text(e.protectedItem() ? tr(L"只读", L"Locked") : tr(L"未知", L"N/A"),
                       {right - pad - 42, footer - 12, 42, 24}, 12, p.muted, false, DT_RIGHT);
        }
        if (clip)
            RestoreDC(g.dc, clip);
        drawEnd = end;
    }
    if (saved)
        RestoreDC(g.dc, saved);
}
inline Screen::Drop Screen::locateDrop(int x, int y) const {
    if (motionGroup >= 0 || !dragging() || x < 18 || x > width - 18 || y < 0 || y >= height)
        return {};
    // A drop on a card takes its position. A header appends the item to that category.
    if (overview() && y >= top() - 31 && y < top() + rowH()) {
        int slot = 0;
        if (y >= top())
            while (slot < 3 && x >= card(slot + 1).x - 5)
                ++slot;
        slot = std::min(slot, int(rows.size()));
        return {-1, slot, card(slot)};
    }
    if (pinnedGrid() && y >= top() && y < height - bottom()) {
        for (int j = 0; j < page * 4; ++j) {
            Box box = card(j);
            if (box.contains(x, y))
                return {-1, std::min(int(rows.size()) - 1, offset * 4 + j), box};
        }
    }
    if (!overview() || y < groupTop() || y >= groupBottom())
        return {};
    for (int k = 0; k < CategoryCount; ++k) {
        if (!showGroup(k))
            continue;
        int header = groupTop() + groupY(k) - offset;
        if (y < header || y >= groupTop() + groupY(k + 1) - offset)
            continue;
        if (y < header + groupStep())
            return {k, int(groups[k].size()), {20, header, width - 40, groupStep() - 7}};
        int column = 0;
        while (column < 3 && x >= card(column + 1).x - 5)
            ++column;
        int j = (y - header - groupStep()) / itemStep() * 4 + column;
        return {k, std::min(j, int(groups[k].size())), groupCard(k, j)};
    }
    return {};
}
inline void Screen::drawDrag(Canvas& g, const Palette& p) {
    auto dest = locateDrop(pointerX, pointerY);
    Str tip = tr(L"移至分类或常用区", L"Move to a category or pin");
    if (dest.valid()) {
        Box b = dest.mark;
        if (dest.lane >= 0) {
            int bottom = std::min(groupBottom(), b.y + b.h);
            b.y = std::max(b.y, groupTop());
            b.h = bottom - b.y;
        }
        if (b.h > 4) {
            g.round({b.x + 4, b.y + 2, 4, b.h - 4}, 2, p.active);
            g.round({b.x + 4, b.y + 1, b.w - 8, 3}, 1, p.active);
        }
        tip = dest.lane < 0 ? tr(L"常用应用", L"Pinned") : model.labelFor(dest.lane);
        if (dest.lane < 0 || dest.position < int(groups[dest.lane].size()))
            tip += tr(L"  ·  第 ", L"  ·  #") + to_wstring(dest.position + 1) + tr(L" 位", L"");
    }
    if (!dest.valid() && pinnedGrid())
        tip = tr(L"拖到其他常用应用上", L"Drag onto another pinned app");
    Box tag{std::clamp(pointerX + 14, 4, std::max(4, width - 180)), std::max(2, pointerY - 41), 174, 34};
    g.round(tag, 8, dest.valid() ? p.active : p.muted);
    g.text(tip, tag, 13, p.accentText, true, DT_CENTER);
}
} // namespace st
