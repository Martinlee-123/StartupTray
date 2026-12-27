#pragma once
namespace st {
enum class Glyph {
    Home,
    Grid,
    Layers,
    Pulse,
    Delay,
    Clock,
    Trend,
    Timeline,
    Guide,
    Tray,
    Options,
    Work,
    Chat,
    Stars,
    Sync,
    Web,
    Games,
    Music,
    Shield,
    Folder,
    Power,
    Keyboard,
    Palette,
    Bell,
    Display
};
inline void symbol(Canvas& g, Glyph type, int x, int y, COLORREF ink) {
    auto l = [&](int a, int b, int c, int d) { g.line(x + a, y + b, x + c, y + d, ink, 1.65f); };
    auto r = [&](int a, int b, int w, int h, int rad = 2) {
        g.stroke({x + a, y + b, w, h}, ink, rad, 1.55f);
    };
    auto o = [&](int a, int b, int radius, int angle = 0, int length = 360) {
        g.arc(x + a, y + b, radius, float(angle), float(length), ink);
    };
    auto dot = [&](int a, int b) { g.round({x + a - 1, y + b - 1, 3, 3}, 2, ink); };
    switch (type) {
    case Glyph::Home:
        l(-9, -1, 0, -8);
        l(0, -8, 9, -1);
        l(-7, -2, -7, 7);
        l(7, -2, 7, 7);
        l(-7, 7, -2, 7);
        l(2, 7, 7, 7);
        l(-2, 7, -2, 1);
        l(2, 7, 2, 1);
        l(-2, 1, 2, 1);
        break;
    case Glyph::Grid:
        for (int a : {-8, 2})
            for (int b : {-8, 2})
                r(a, b, 6, 6);
        break;
    case Glyph::Layers:
        l(-9, -3, 0, -8);
        l(0, -8, 9, -3);
        l(-9, -3, 0, 2);
        l(0, 2, 9, -3);
        l(-9, 2, 0, 7);
        l(0, 7, 9, 2);
        break;
    case Glyph::Pulse:
        l(-9, 0, -5, 0);
        l(-5, 0, -2, -7);
        l(-2, -7, 2, 7);
        l(2, 7, 5, 0);
        l(5, 0, 9, 0);
        break;
    case Glyph::Clock:
        o(0, 0, 8, -140, 352);
        l(-7, -8, -7, -4);
        l(-7, -4, -3, -4);
        l(0, -4, 0, 0);
        l(0, 0, 4, 2);
        break;
    case Glyph::Delay:
        o(0, 1, 7);
        l(-3, -9, 3, -9);
        l(0, -9, 0, -6);
        l(0, 1, 3, -2);
        l(6, -4, 8, -6);
        break;
    case Glyph::Timeline:
        l(-6, -6, -6, 6);
        for (int b : {-6, 0, 6}) {
            dot(-6, b);
            l(-1, b, b == 0 ? 4 : 8, b);
        }
        break;
    case Glyph::Trend:
        l(-8, 7, -8, -7);
        l(-8, 7, 8, 7);
        l(-4, 1, 0, -3);
        l(0, -3, 3, 0);
        l(3, 0, 8, -6);
        break;
    case Glyph::Guide:
        r(-7, -8, 14, 16, 3);
        l(-3, -3, 3, -3);
        l(-3, 1, 1, 1);
        break;
    case Glyph::Tray:
        r(-8, -7, 16, 14, 3);
        l(-8, 1, -4, 1);
        l(-4, 1, -2, 3);
        l(-2, 3, 2, 3);
        l(2, 3, 4, 1);
        l(4, 1, 8, 1);
        break;
    case Glyph::Options:
        l(-8, -4, -5, -4);
        o(-3, -4, 2);
        l(-1, -4, 8, -4);
        l(-8, 4, 1, 4);
        o(3, 4, 2);
        l(5, 4, 8, 4);
        break;
    case Glyph::Work:
        r(-8, -5, 16, 12, 2);
        l(-3, -5, -3, -8);
        l(-3, -8, 3, -8);
        l(3, -8, 3, -5);
        l(-8, 0, 8, 0);
        l(0, 0, 0, 2);
        break;
    case Glyph::Chat:
        r(-8, -7, 16, 12, 4);
        l(-5, 5, -5, 8);
        l(-5, 8, 0, 5);
        dot(-4, -1);
        dot(0, -1);
        dot(4, -1);
        break;
    case Glyph::Stars:
        for (int a : {-1, 1})
            for (int b : {-1, 1}) {
                l(-1, 8 * b, -1 + 2 * a, 2 * b);
                l(-1 + 2 * a, 2 * b, -1 + 7 * a, 0);
            }
        l(5, -6, 9, -6);
        l(7, -8, 7, -4);
        break;
    case Glyph::Sync:
        o(-5, 2, 4, 90, 185);
        o(0, -1, 5, 185, 185);
        o(5, 3, 3, -95, 185);
        l(-5, 6, 5, 6);
        break;
    case Glyph::Web:
        o(0, 0, 8);
        l(-8, 0, 8, 0);
        o(-8, 0, 11, -43, 86);
        o(8, 0, 11, 137, 86);
        break;
    case Glyph::Games:
        r(-9, -6, 18, 12, 5);
        l(-6, 0, -2, 0);
        l(-4, -2, -4, 2);
        dot(3, 1);
        dot(6, -2);
        break;
    case Glyph::Music:
        l(-3, 4, -3, -6);
        l(-3, -6, 7, -8);
        l(7, -8, 7, 2);
        o(-5, 5, 2);
        o(5, 3, 2);
        break;
    case Glyph::Shield:
        l(-7, -5, 0, -8);
        l(7, -5, 0, -8);
        l(-7, -5, -6, 3);
        l(7, -5, 6, 3);
        l(-6, 3, 0, 8);
        l(6, 3, 0, 8);
        l(-3, 0, -1, 2);
        l(-1, 2, 3, -2);
        break;
    case Glyph::Power:
        o(0, 0, 8, -61, 302);
        l(0, -9, 0, -1);
        break;
    case Glyph::Keyboard:
        r(-9, -6, 18, 12);
        for (int i : {-5, 0, 5})
            dot(i, -2);
        l(-4, 2, 4, 2);
        break;
    case Glyph::Palette:
        o(0, 0, 8);
        dot(-4, -2);
        dot(1, -4);
        dot(4, 0);
        dot(-2, 3);
        break;
    case Glyph::Bell:
        o(0, -2, 6, 180, 180);
        l(-6, -2, -7, 5);
        l(6, -2, 7, 5);
        l(-7, 5, 7, 5);
        l(-1, 8, 1, 8);
        break;
    case Glyph::Display:
        r(-8, -7, 16, 12);
        l(0, 5, 0, 8);
        l(-4, 8, 4, 8);
        break;
    default:
        r(-8, -4, 16, 11);
        l(-8, -2, -8, -7);
        l(-8, -7, -2, -7);
        l(-2, -7, 1, -4);
        break;
    }
}
inline Glyph categoryGlyph(int k) {
    constexpr Glyph icons[] = {Glyph::Work,   Glyph::Chat,    Glyph::Stars, Glyph::Sync,
                               Glyph::Web,    Glyph::Games,   Glyph::Music, Glyph::Options,
                               Glyph::Shield, Glyph::Display, Glyph::Folder};
    return k >= 0 && k < BuiltinCount ? icons[k] : Glyph::Folder;
}
inline COLORREF categoryTone(int k, bool dark = false) {
    constexpr COLORREF tones[] = {RGB(47, 109, 212), RGB(5, 140, 106),  RGB(128, 79, 205), RGB(10, 131, 204),
                                  RGB(13, 139, 164), RGB(83, 74, 184),  RGB(202, 64, 112), RGB(45, 110, 147),
                                  RGB(32, 133, 97),  RGB(91, 106, 146), RGB(182, 106, 28)};
    return blend(tones[std::max(0, k) % BuiltinCount], RGB(255, 255, 255), dark ? 45 : 0);
}
} // namespace st
