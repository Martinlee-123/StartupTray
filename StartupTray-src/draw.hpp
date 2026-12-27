#pragma once
#include "preferences.hpp"

namespace st {
struct Box {
    int x = 0, y = 0, w = 0, h = 0;
    bool contains(int a, int b) const { return a >= x && a < x + w && b >= y && b < y + h; }
};
struct Palette {
    COLORREF bg, surface, bar, ink, muted, edge, active, soft, hover, accentText, alert;
};
inline COLORREF blend(COLORREF a, COLORREF b, int weight) {
    const auto channel = [weight](int x, int y) { return (x * (100 - weight) + y * weight + 50) / 100; };
    return RGB(channel(GetRValue(a), GetRValue(b)), channel(GetGValue(a), GetGValue(b)),
               channel(GetBValue(a), GetBValue(b)));
}
inline Palette systemPalette(bool dark) {
    if (dark)
        return {RGB(19, 23, 33),    RGB(31, 37, 51), RGB(25, 30, 42),    RGB(241, 245, 255),
                RGB(165, 178, 201), RGB(50, 60, 79), RGB(146, 167, 255), RGB(43, 55, 91),
                RGB(40, 48, 69),    RGB(20, 30, 62), RGB(255, 199, 114)};
    return {RGB(246, 248, 252), RGB(255, 255, 255), RGB(236, 240, 247), RGB(25, 33, 55),
            RGB(92, 105, 130),  RGB(225, 230, 240), RGB(65, 85, 222),   RGB(231, 237, 255),
            RGB(239, 243, 255), RGB(255, 255, 255), RGB(164, 80, 12)};
}
inline Palette theme(bool dark, int accent = 0) {
    Palette p = systemPalette(dark);
    if (accent == 1) {
        p.active = dark ? RGB(91, 219, 186) : RGB(10, 115, 101);
        p.soft = dark ? RGB(28, 71, 70) : RGB(217, 245, 238);
        p.hover = dark ? RGB(34, 66, 67) : RGB(231, 248, 242);
        p.bg = dark ? RGB(16, 30, 36) : RGB(243, 248, 247);
    } else if (accent == 2) {
        p.active = dark ? RGB(197, 166, 255) : RGB(112, 70, 193);
        p.soft = dark ? RGB(56, 47, 90) : RGB(241, 233, 255);
        p.hover = dark ? RGB(58, 49, 74) : RGB(246, 241, 254);
        p.bg = dark ? RGB(26, 24, 41) : RGB(247, 246, 252);
    }
    return p;
}
inline bool darkMode() {
    DWORD v = 1, n = sizeof(v);
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                 L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &v, &n);
    return v == 0;
}
inline HFONT makeFont(int size, bool bold) {
    return CreateFontW(-size, 0, 0, 0, bold ? FW_SEMIBOLD : FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH,
                       tr(L"Microsoft YaHei UI", L"Segoe UI"));
}
struct Canvas {
    HDC dc;
    int dpi;
    int origin = 0; // Horizontal content origin, in DIPs. The sidebar is to its left.
    std::map<int, HFONT> fonts;
    Canvas(HDC d, int p) : dc(d), dpi(p) { SetBkMode(dc, TRANSPARENT); }
    ~Canvas() {
        for (auto& f : fonts)
            DeleteObject(f.second);
    }
    int px(int n) const { return MulDiv(n, dpi, 96); }
    float f(float n) const { return n * dpi / 96.f; }
    RECT rect(Box r) const { return {px(r.x + origin), px(r.y), px(r.x + r.w + origin), px(r.y + r.h)}; }
    static Gdiplus::Color col(COLORREF c) {
        return Gdiplus::Color(255, GetRValue(c), GetGValue(c), GetBValue(c));
    }
    void fill(Box b, COLORREF c) {
        RECT r = rect(b);
        HBRUSH br = CreateSolidBrush(c);
        FillRect(dc, &r, br);
        DeleteObject(br);
    }
    void round(Box r, int radius, COLORREF c) {
        using namespace Gdiplus;
        if (r.w < 1 || r.h < 1)
            return;
        Graphics g(dc);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetPixelOffsetMode(PixelOffsetModeHalf);
        SolidBrush brush(col(c));
        float x = f(r.x + origin), y = f(r.y), w = f(r.w), h = f(r.h),
              d = std::min(f(2 * radius), std::min(w, h));
        if (r.w == r.h && r.w <= 2 * radius) {
            g.FillEllipse(&brush, x, y, w, h);
            return;
        }
        GraphicsPath p;
        p.AddArc(x, y, d, d, 180, 90);
        p.AddArc(x + w - d, y, d, d, 270, 90);
        p.AddArc(x + w - d, y + h - d, d, d, 0, 90);
        p.AddArc(x, y + h - d, d, d, 90, 90);
        p.CloseFigure();
        g.FillPath(&brush, &p);
    }
    void line(int x, int y, int x2, int y2, COLORREF c, float width = 1.45f) {
        using namespace Gdiplus;
        Graphics g(dc);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        Pen p(col(c), f(width));
        p.SetLineCap(LineCapRound, LineCapRound, DashCapRound);
        g.DrawLine(&p, f(x + origin), f(y), f(x2 + origin), f(y2));
    }
    HFONT getFont(int pts, bool bold) {
        int key = pts * 2 + int(bold);
        auto& font = fonts[key];
        if (!font)
            font = makeFont(px(pts), bold);
        return font;
    }
    bool fits(const Str& s, int width, int pts) {
        auto old = SelectObject(dc, getFont(pts, false));
        SIZE size{};
        bool ok = GetTextExtentPoint32W(dc, s.c_str(), int(s.size()), &size);
        SelectObject(dc, old);
        return ok && size.cx < px(width);
    }
    void text(const Str& s, Box b, int pts, COLORREF c, bool bold = false, int align = DT_LEFT) {
        if (b.w <= 0 || s.empty())
            return;
        auto old = SelectObject(dc, getFont(pts, bold));
        RECT r = rect(b);
        SetTextColor(dc, c);
        DrawTextW(dc, s.c_str(), int(s.size()), &r,
                  align | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        SelectObject(dc, old);
    }
    void icon(HICON ic, int x, int y, int size) {
        if (ic)
            DrawIconEx(dc, px(x + origin), px(y), ic, px(size), px(size), 0, nullptr, DI_NORMAL);
    }
    void brand(int x, int y, int size) {
        const int desired = px(size);
        const int source = desired <= 24   ? 24
                           : desired <= 32 ? 32
                           : desired <= 40 ? 40
                           : desired <= 48 ? 48
                           : desired <= 64 ? 64
                                           : 128;
        auto h = HICON(LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1), IMAGE_ICON, source, source,
                                  LR_SHARED));
        icon(h, x, y, size);
    }
    void gear(int x, int y, COLORREF color, COLORREF surface) {
        for (int i = -1; i <= 1; i += 2) {
            line(x + 6 * i, y, x + 9 * i, y, color, 2.6f);
            line(x, y + i * 6, x, y + i * 9, color, 2.6f);
            for (int j = -1; j <= 1; j += 2)
                line(x + i * 4, y + j * 4, x + i * 6, y + j * 6, color, 2.6f);
        }
        round({x - 8, y - 8, 16, 16}, 8, color);
        round({x - 6, y - 6, 12, 12}, 6, surface);
        round({x - 3, y - 3, 6, 6}, 3, color);
    }
    void pin(int x, int y, COLORREF c, bool on) {
        using namespace Gdiplus;
        Graphics g(dc);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.TranslateTransform(f(x + origin), f(y));
        g.RotateTransform(34);
        Pen p(col(c), f(1.45f));
        p.SetLineCap(LineCapRound, LineCapRound, DashCapRound);
        GraphicsPath path;
        const PointF pts[] = {{f(-4), f(-7)}, {f(4), f(-7)}, {f(3), f(-5)}, {f(3), f(0)},
                              {f(6), f(3)},   {f(-6), f(3)}, {f(-3), f(0)}, {f(-3), f(-5)}};
        path.AddPolygon(pts, 8);
        SolidBrush br(col(c));
        if (on)
            g.FillPath(&br, &path);
        g.DrawPath(&p, &path);
        g.DrawLine(&p, 0.f, f(3), 0.f, f(8));
    }
    void arrow(int x, int y, COLORREF c, int dir = 1) {
        line(x - 2 * dir, y - 4, x + 2 * dir, y, c);
        line(x + 2 * dir, y, x - 2 * dir, y + 4, c);
    }
    void refresh(int x, int y, COLORREF c) {
        x += origin;
        using namespace Gdiplus;
        Graphics g(dc);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        Pen p(col(c), f(1.6f));
        g.DrawArc(&p, f(x - 7), f(y - 7), f(14), f(14), 5.f, 325.f);
        g.DrawLine(&p, f(x + 6), f(y - 3), f(x + 6), f(y - 8));
        g.DrawLine(&p, f(x + 6), f(y - 3), f(x + 1), f(y - 3));
    }
    void search(int x, int y, COLORREF c) {
        x += origin;
        using namespace Gdiplus;
        Graphics g(dc);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        Pen p(col(c), f(1.5f));
        g.DrawEllipse(&p, f(x - 7), f(y - 7), f(11), f(11));
        g.DrawLine(&p, f(x + 3), f(y + 3), f(x + 8), f(y + 8));
    }
    void toggle(int x, int y, bool on, const Palette& p, COLORREF face, double progress = 1) {
        const auto track = blend(p.muted, face, 53);
        round({x, y, 42, 22}, 11, on ? p.active : track);
        int pos = x + 3 + int(20 * (on ? progress : 1 - progress) + 0.5);
        round({pos, y + 4, 16, 16}, 8, blend(on ? p.active : track, RGB(0, 0, 0), 11));
        round({pos, y + 3, 16, 16}, 8, on ? p.accentText : RGB(255, 255, 255));
    }
    void panel(Box b, const Palette& p, bool hot = false, int radius = 13) {
        round({b.x, b.y + 1, b.w, b.h}, radius, blend(p.bg, p.muted, 10));
        round(b, radius, hot ? blend(p.active, p.edge, 25) : p.edge);
        round({b.x + 1, b.y + 1, b.w - 2, b.h - 2}, radius - 1,
              hot ? blend(p.surface, p.hover, 55) : p.surface);
    }
    void arc(int x, int y, int r, float start, float sweep, COLORREF c, float thick = 1.6f) {
        if (sweep <= 0)
            return;
        using namespace Gdiplus;
        Graphics g(dc);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        Pen pen(col(c), f(thick));
        g.DrawArc(&pen, f(x + origin - r), f(y - r), f(2 * r), f(2 * r), start, sweep);
    }
    void stroke(Box box, COLORREF c, int radius = 4, float penWidth = 1.65f, bool dashed = false) {
        using namespace Gdiplus;
        Graphics g(dc);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        Pen pen(col(c), f(penWidth));
        if (dashed) {
            const REAL pattern[] = {3.0f, 2.3f};
            pen.SetDashPattern(pattern, 2);
            pen.SetDashCap(DashCapRound);
        }
        float x = f(box.x + origin), y = f(box.y), w = f(box.w), h = f(box.h), d = f(2 * radius);
        GraphicsPath a;
        a.AddArc(x, y, d, d, 180, 90);
        a.AddArc(x + w - d, y, d, d, 270, 90);
        a.AddArc(x + w - d, y + h - d, d, d, 0, 90);
        a.AddArc(x, y + h - d, d, d, 90, 90);
        a.CloseFigure();
        g.DrawPath(&pen, &a);
    }
    void wash(Box b, COLORREF left, COLORREF right, int radius = 16) {
        using namespace Gdiplus;
        Graphics g(dc);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetPixelOffsetMode(PixelOffsetModeHalf);
        float x = f(b.x + origin), y = f(b.y), w = f(b.w), h = f(b.h), d = f(2 * radius);
        LinearGradientBrush brush(PointF(x - 1, y), PointF(x + w + 1, y + h), col(left), col(right));
        GraphicsPath a;
        a.AddArc(x, y, d, d, 180, 90);
        a.AddArc(x + w - d, y, d, d, 270, 90);
        a.AddArc(x + w - d, y + h - d, d, d, 0, 90);
        a.AddArc(x, y + h - d, d, d, 90, 90);
        a.CloseFigure();
        g.FillPath(&brush, &a);
    }
};
struct AppIcon {
    Str target, stamp;
    ULONGLONG scan = 0, used = 0, serial = 0, retryAt = 0;
    HICON icon = nullptr;
    AppIcon() = default;
    AppIcon(const AppIcon&) = delete;
    ~AppIcon() {
        if (icon)
            DestroyIcon(icon);
    }
};
struct IconCache {
    bool defer = false, unavailable = false;
    bool placeholderOnly() const { return defer || unavailable; }
    std::map<Str, AppIcon> images;
    ULONGLONG scan = 1, clock = 0, revision = 0;
    void trim(size_t limit) {
        while (images.size() > limit) {
            auto oldest = std::min_element(images.begin(), images.end(), [](const auto& a, const auto& b) {
                return a.second.used < b.second.used;
            });
            images.erase(oldest);
        }
    }
    const AppIcon& get(const Entry& entry, bool demo) {
        if (placeholderOnly()) {
            static const AppIcon placeholder{};
            return placeholder;
        }
        Str id = entry.id();
        auto found = images.find(id);
        if (found == images.end()) {
            trim(63);
            found = images.try_emplace(id).first;
        }
        auto& a = found->second;
        a.used = ++clock;
        if (a.scan == scan)
            return a;
        a.scan = scan;
        Str target = demo ? entry.cmd
                     : !entry.identity.target.empty()
                         ? entry.identity.target
                         : (folder(entry.src) ? entry.cmd : executable(entry.cmd));
        Str stamp;
        if (!demo && extension(target) == L".exe" && local(target)) {
            WIN32_FILE_ATTRIBUTE_DATA data{};
            if (GetFileAttributesExW(target.c_str(), GetFileExInfoStandard, &data) &&
                !(data.dwFileAttributes &
                  (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_OFFLINE)))
                stamp = fileStamp(data);
        }
        if (!a.serial || target != a.target || stamp != a.stamp ||
            (!stamp.empty() && !a.icon && GetTickCount64() >= a.retryAt)) {
            if (a.icon)
                DestroyIcon(a.icon);
            a.icon = nullptr;
            a.target = target;
            a.stamp = stamp;
            a.serial = ++revision;
            if (!stamp.empty()) {
                ExtractIconExW(a.target.c_str(), 0, &a.icon, nullptr, 1);
                if (!a.icon)
                    a.retryAt = GetTickCount64() + 20000;
            }
        }
        return a;
    }
};
} // namespace st
