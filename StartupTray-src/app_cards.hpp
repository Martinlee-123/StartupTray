#pragma once
namespace st {
inline void Screen::appImage(Canvas& g, const Palette&, int idx, int x, int y, int size) {
    const auto& e = model.db.entries[idx];
    const auto& data = cache.get(e, model.demo);
    if (data.icon) {
        g.icon(data.icon, x, y, size);
        return;
    }
    const int k = model.group(e);
    const auto name = friendlyName(e);
    // Sample applications have no executable. Keep them visually distinct in the offline demo.
    COLORREF c = categoryTone(k);
    if (preview()) {
        constexpr COLORREF colors[] = {
            RGB(26, 115, 219), RGB(35, 57, 94),   RGB(87, 95, 219),  RGB(4, 145, 87),
            RGB(47, 97, 205),  RGB(10, 133, 89),  RGB(204, 78, 42),  RGB(131, 66, 180),
            RGB(16, 153, 90),  RGB(34, 115, 228), RGB(38, 94, 220),  RGB(21, 130, 143),
            RGB(4, 135, 112),  RGB(53, 61, 72),   RGB(187, 117, 19), RGB(19, 116, 178)};
        c = colors[idx % std::size(colors)];
    }
    Box tile{x, y, size, size};
    g.wash(tile, blend(c, RGB(255, 255, 255), 14), blend(c, RGB(0, 0, 0), 8), size / 4);
    if (k == Office || k >= BuiltinCount || size < 24)
        g.text(name.substr(0, 1), tile, size / 2, RGB(255, 255, 255), true, DT_CENTER);
    else
        symbol(g, categoryGlyph(k), x + size / 2, y + size / 2, RGB(255, 255, 255));
}
inline void Screen::drawQuickHeader(Canvas& g, const Palette& p) {
    const int w = width;
    int on = 0;
    for (int idx : rows)
        on += model.db.entries[idx].state.enabled();
    g.wash({12, 11, w - 24, 63}, blend(p.soft, p.active, 7), blend(p.soft, p.surface, 44), 15);
    g.brand(25, 25, 35);
    g.text(tr(L"常用应用", L"Pinned apps"), {72, 17, w - 180, 27}, 16, p.ink, true);
    Str sub = tr(L"已开启 ", L"Enabled ") + to_wstring(on) + L" / " + to_wstring(rows.size());
    if (cache.defer)
        sub += tr(L"   ·   补充信息中…", L"   ·   Loading…");
    else if (cache.unavailable)
        sub = tr(L"读取失败 · F5 重试", L"Details unavailable · F5");
    else if (preview())
        sub += tr(L"    ·    演示模式", L"    ·    Demo");
    g.text(sub, {72, 43, w - 180, 21}, 12, p.muted);
    for (int k = 0; k < 2; ++k) {
        int x = w - (k ? 40 : 78);
        Box b{x - 16, 26, 32, 33};
        if (control({k ? Hide : Refresh}, b))
            g.round(b, 9, p.surface);
        if (!k)
            g.refresh(x, 42, p.muted);
        else {
            g.line(x - 4, 38, x + 4, 46, p.muted);
            g.line(x + 4, 38, x - 4, 46, p.muted);
        }
    }
    int count = std::min<int>(page, rows.size());
    if (count)
        g.panel({12, top() - 2, w - 24, count * rowH() + 4}, p, false, 14);
}
inline void Screen::drawApp(Canvas& g, const Palette& p, int idx, int j, bool hot) {
    const auto& e = model.db.entries[idx];
    const bool known = e.state.known(), on = e.state.enabled();
    const auto green = dark ? RGB(92, 216, 175) : RGB(7, 127, 90);
    const auto status = !known ? tr(L"未知", L"Unknown")
                        : on   ? tr(L"已开启", L"Enabled")
                               : tr(L"已关闭", L"Disabled");
    const auto color = !known ? p.alert : on ? green : p.muted;
    const auto locked = tr(L"只读", L"Locked");
    if (full) {
        const Box c = card(j);
        int right = c.x + c.w, footer = c.y + c.h - (c.h < 105 ? 20 : 24);
        bool pinned = model.pins.has(e);
        const int pad = c.w < 175 ? 10 : 14;
        g.panel(c, p, hot, 14);
        control({Info, idx}, c);
        const bool thin = c.w < 181;
        const int size = thin ? 28 : c.h < 105 ? 32 : 38;
        const int cy = c.y + (c.h - (c.h < 105 ? 36 : 44)) / 2;
        const int left = c.x + pad;
        int tx = left + size + (thin ? 7 : 10);
        appImage(g, p, idx, left, cy - size / 2, size);
        const bool meta = !simple && c.w >= 155 && c.h >= 94;
        Str label = friendlyName(e);
        int available = right - tx - 33;
        g.text(label, {tx, cy - (meta ? 23 : 13), available, 26}, g.fits(label, available - 3, 15) ? 15 : 13,
               p.ink, true);
        if (meta)
            g.text(overview() ? model.labelFor(model.group(e)) : cardSource(e.src),
                   {tx, cy + 2, right - tx - 15, 21}, 12, p.muted);
        bool pinHot = control({PinIt, idx}, {right - 36, c.y + 3, 34, 36});
        if (pinHot)
            g.round({right - 33, c.y + 7, 27, 28}, 8, p.soft);
        g.pin(right - 20, c.y + 21, pinned ? p.active : p.muted, pinned);
        if (!simple && c.h >= 106)
            g.fill({left, footer - 23, c.w - 2 * pad, 1}, blend(p.edge, p.surface, 25));
        g.round({left, footer - 3, 7, 7}, 4, !known ? p.alert : on ? green : blend(p.muted, p.surface, 30));
        g.text(status, {left + 13, footer - 12, c.w - pad - 77, 24}, 12, color);
        if (e.writable()) {
            bool selected = control({Modify, idx}, {right - 65, footer - 17, 62, 34});
            if (selected)
                g.round({right - pad - 48, footer - 16, 54, 32}, 14, p.soft);
            drawToggle(g, right - pad - 42, footer - 11, e, p, p.surface);
        } else
            g.text(locked, {right - pad - 45, footer - 12, 45, 24}, 12, p.muted, false, DT_RIGHT);
        return;
    }
    int y = top() + j * rowH(), mid = y + rowH() / 2, cx = width - 51;
    if (hot)
        g.round({16, y + 2, width - 32, rowH() - 4}, 10, p.hover);
    if (j)
        g.fill({66, y, width - 94, 1}, p.edge);
    control({Info, idx}, {16, y + 2, width - 105, rowH() - 4});
    if (cache.placeholderOnly()) {
        // Do not paint a guessed category icon while the shortcut is resolving.
        g.round({27, mid - 15, 30, 30}, 8, p.soft);
        g.text(e.display.substr(0, 1), {27, mid - 15, 30, 30}, 14, p.active, true, DT_CENTER);
    } else
        appImage(g, p, idx, 27, mid - 15, 30);
    g.text(friendlyName(e), {69, y + 3, width - 158, 23}, 14, p.ink, true);
    Str summary =
        cache.placeholderOnly() ? Str(status) : model.labelFor(model.group(e)) + L"   ·   " + status;
    g.text(summary, {69, y + 25, width - 158, 21}, 12, p.muted);
    if (cache.unavailable) {
        control({Refresh}, {cx - 33, mid - 20, 66, 40});
        g.text(tr(L"重试", L"Retry"), {cx - 30, y, 60, rowH()}, 12, p.active, true, DT_CENTER);
        return;
    }
    control({e.writable() ? Modify : Info, idx}, {cx - 33, mid - 20, 66, 40});
    if (e.writable())
        drawToggle(g, cx - 21, mid - 11, e, p, p.surface);
    else
        g.text(locked, {cx - 30, y, 60, rowH()}, 12, p.muted, false, DT_CENTER);
}
} // namespace st
