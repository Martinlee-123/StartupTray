#include <cstdlib>
#include <psapi.h>
using namespace st;
static int checks = 0;
#define CHECK(x)                                                                                             \
    do {                                                                                                     \
        ++checks;                                                                                            \
        if (!(x)) {                                                                                          \
            std::fprintf(stderr, "CHECK failed at %d: %s\n", __LINE__, #x);                                  \
            std::exit(1);                                                                                    \
        }                                                                                                    \
    } while (false)
static void seed(Model& m) {
    m.demo = true;
    m.db.entries = {
        {User, L"WeChat", L"C:\\Apps\\WeChat\\WeChat.exe", L"微信"},
        {User, L"Steam", L"C:\\Apps\\Steam\\Steam.exe", L"Steam", L"", Approval{}.flip()},
        {User, L"OneDrive", L"C:\\Apps\\OneDrive.exe", L"OneDrive"},
        {Personal, L"网易云游戏.lnk", L"C:\\Apps\\网易云游戏.lnk", L"网易云游戏", L"x", Approval{}.flip()},
        {Machine, L"Steam", L"C:\\Installed\\Steam.exe", L"Steam"},
        {Machine32, L"WeGame", L"C:\\Apps\\WeGame.exe", L"WeGame", L"", Approval{}.flip()},
        {Shared, L"工具.lnk", L"C:\\Apps\\Tools.lnk", L"系统工具", L"stamp", Approval::invalid()}};
    m.reload();
}
static void logic() {
    Approval a;
    auto b = a.flip();
    auto c = b.flip();
    CHECK(a.enabled() && a.known() && !b.enabled() && b.known() && c.enabled());
    CHECK(b.bytes[0] == 3 && c.bytes[0] == 2);
    CHECK(!(a == c) && a == decode(encode(a)) && b == decode(encode(b)));
    CHECK(transition(a, b) && transition(b, a) && !transition(a, c));
    CHECK(!Approval::invalid().flip().known());
    BYTE bytes[12] = {6};
    auto six = Approval::from(bytes, 12, REG_BINARY);
    CHECK(six.enabled() && six.flip().bytes[0] == 7 && six.flip().flip() == six);
    CHECK(!transition(b, six));
    for (int v : {0, 1, 4, 5, 8, 127, 255}) {
        bytes[0] = BYTE(v);
        CHECK(!Approval::from(bytes, 12, REG_BINARY).known());
    }
    CHECK(!Approval::from(bytes, 11, REG_BINARY).known() && !Approval::from(bytes, 12, REG_SZ).known());
    CHECK(!decode(L"garbage").known());
    CHECK(approval(Machine32).find(L"Run32") != Str::npos);
    CHECK(approval(Shared) == approval(Personal) && hive(Shared) != hive(Personal));
    CHECK(executable(L"\"C:\\Program Files\\Test\\test.exe\" /q") == L"C:\\Program Files\\Test\\test.exe");
    CHECK(executable(L"C:\\Program Files\\App.exe --x") == L"C:\\Program Files\\App.exe");
    CHECK(!local(L"\\\\example\\test.exe"));
    Model m;
    seed(m);
    CHECK(m.group(m.db.entries[0]) == Social && m.group(m.db.entries[1]) == Play);
    CHECK(m.group(m.db.entries[2]) == Cloud && m.group(m.db.entries[6]) == Unsorted);
    CHECK(m.visible(true, L"", Play).size() == 4);
    CHECK(m.visible(true, L"云盘同步").size() == 1);
    CHECK(m.visible(true, L"全局").size() == 2);
    CHECK(!m.assign(m.db.entries[1], Utility));
    CHECK(m.group(m.db.entries[1]) == Utility && m.group(m.db.entries[4]) == Play);
    CHECK(m.visible(true, L"", Play).size() == 3 && m.visible(false).size() == 4);
    CHECK(!m.db.entries[1].state.enabled() && !m.undo(nullptr));
    CHECK(m.group(m.db.entries[1]) == Play && m.assignments.ids.empty());
    CHECK(m.assign(m.db.entries[2], CategoryCount) == ERROR_INVALID_PARAMETER);
    CHECK(classify(Entry{User, L"Other", L"helper.exe --flag WeChat.exe"}).group == Unsorted);
    CHECK(classify(Entry{User, L"MicrosoftEdgeAutoLaunch_0000"}).group == Browser);
    CHECK(classify(Entry{Machine, L"sysdiag"}).group == Security);
    CHECK(classify(Entry{Machine, L"Windows 安全中心"}).group == Security);
    CHECK(classify(Entry{Machine, L"RtkAudUService"}).group == System);
    CHECK(classify(Entry{Shared, L"发送到 OneNote.lnk"}).group == Office);
    CHECK(classify(Entry{User, L"Custom", L"powershell.exe -File OneDrive.ps1"}).group == Unsorted);
    CHECK(classify(Entry{User, L"com.minimax.agent.cn"}).group == Assistant);
    CHECK(classify(Entry{Personal, L"random script.cmd"}).group == Unsorted);
    Model persistent;
    persistent.assignments.path = L".\\category-test-" + to_wstring(GetCurrentProcessId()) + L".dat";
    CHECK(GetFileAttributesW(persistent.assignments.path.c_str()) == INVALID_FILE_ATTRIBUTES);
    CHECK(!persistent.assign(m.db.entries[0], Utility));
    Model loaded;
    loaded.assignments.path = persistent.assignments.path;
    CHECK(loaded.assignments.load() && loaded.group(m.db.entries[0]) == Utility);
    CHECK(!loaded.assign(m.db.entries[0], -1) && loaded.group(m.db.entries[0]) == Social);
    CHECK(DeleteFileW(loaded.assignments.path.c_str()));
    persistent.db = m.db;
    CHECK(!persistent.arrange(5, Play, 0));
    CHECK(persistent.grouped()[Play] == vector<int>({5, 1, 3, 4}));
    CHECK(!persistent.arrange(2, Play, 1));
    loaded.db = m.db;
    CHECK(loaded.assignments.load() && loaded.grouped()[Play] == vector<int>({5, 2, 1, 3, 4}));
    CHECK(loaded.grouped()[Cloud].empty() && loaded.manual(loaded.db.entries[5]) < 0);
    CHECK(!persistent.undo(nullptr) && persistent.grouped()[Play] == vector<int>({5, 1, 3, 4}));
    CHECK(!persistent.undo(nullptr) && persistent.grouped()[Play] == vector<int>({1, 3, 4, 5}));
    CHECK(DeleteFileW(persistent.assignments.path.c_str()));
    CHECK(m.visible(false).size() == 4 && m.visible(true).size() == 7);
    CHECK(m.visible(true, L"sTEam").size() == 2 && m.visible(true, L"网易").size() == 1);
    CHECK(m.visible(true, L"32 位").size() == 1 && m.visible(true, L"no match").empty());
    CHECK(m.visible(true, L"全局").size() == 2);
    m.filter = Model::On;
    CHECK(m.visible(true).size() == 3);
    m.filter = Model::Off;
    CHECK(m.visible(true).size() == 3);
    m.filter = Model::Pinned;
    CHECK(m.visible(true).size() == 4);
    CHECK(!m.pin(m.db.entries[4]) && m.visible(false).size() == 5);
    CHECK(!m.undo(nullptr) && m.visible(false).size() == 4);
    auto& e = m.db.entries;
    CHECK(e[1].id() != e[4].id());
    CHECK(!m.toggle(nullptr, e[1]) && e[1].state.enabled() && e[4].state.enabled());
    CHECK(!m.undo(nullptr) && !e[1].state.enabled() && e[4].state.enabled());
    CHECK(!m.toggle(nullptr, e[0]) && !e[0].state.enabled());
    CHECK(!m.undo(nullptr) && e[0].state == Approval{});
    CHECK(!m.toggle(nullptr, e[0]));
    e[0].state = c;
    CHECK(m.undo(nullptr) == ERROR_REVISION_MISMATCH && e[0].state == c);
    CHECK(!m.toggle(nullptr, e[3]));
    e[3].stamp = L"changed";
    CHECK(m.undo(nullptr) == ERROR_REVISION_MISMATCH);
    CHECK(m.toggle(nullptr, e[6]) == ERROR_NOT_SUPPORTED);
    auto old = e[1];
    e[1].cmd += L" --different";
    CHECK(m.toggle(nullptr, old) == ERROR_REVISION_MISMATCH);
    Entry win{Machine, L"SecurityHealth", L"SecurityHealthSystray.exe", L"test"};
    CHECK(!win.writable() && validChange(nullptr, win, b) == ERROR_REVISION_MISMATCH);
    Pins p;
    p.path = L".\\test-pins-" + to_wstring(GetCurrentProcessId()) + L".dat";
    CHECK(GetFileAttributesW(p.path.c_str()) == INVALID_FILE_ATTRIBUTES);
    CHECK(p.save({e[3].id(), e[0].id()}));
    Pins p2;
    p2.path = p.path;
    CHECK(p2.load() && p.ids == p2.ids);
    CHECK(p.save({}) && p2.load() && p2.ids.empty() && p2.configured);
    CHECK(DeleteFileW(p.path.c_str()));
    std::printf("PASS state codec, source identity, filters, undo, concurrent changes, pins (%d checks)\n",
                checks);
}
static void frame(const wchar_t* png, int width, int height, int dpi, bool dark) {
    app.dpi = dpi;
    app.applyTheme(dark);
    app.layout(width, height);
    int w = app.px(width), h = app.px(height);
    HDC screen = GetDC(nullptr);
    HDC dc = CreateCompatibleDC(screen);
    HBITMAP bmp = CreateCompatibleBitmap(screen, w, h);
    auto old = SelectObject(dc, bmp);
    {
        Canvas g(dc, dpi);
        app.paint(g);
    }
    SelectObject(dc, old);
    if (png) {
        Gdiplus::Bitmap b(bmp, nullptr);
        CLSID enc{0x557cf406, 0x1a04, 0x11d3, {0x9a, 0x73, 0, 0, 0xf8, 0x1e, 0xf3, 0x2e}};
        CHECK(b.Save(png, &enc, nullptr) == Gdiplus::Ok);
    }
    DeleteObject(bmp);
    DeleteDC(dc);
    ReleaseDC(nullptr, screen);
    for (auto& r : app.regions) {
        CHECK(r.rect.x + app.rail >= 0 && r.rect.x + app.rail + r.rect.w <= width && r.rect.y >= 0 &&
              r.rect.y + r.rect.h <= height);
        const auto& box = r.rect;
        auto t = app.hit(box.x + box.w / 2, box.y + box.h / 2);
        if (!(t == r.t))
            printf("HIT size %d %d page %d tab %d expected %d:%d:%d at %d,%d,%d,%d got %d:%d:%d\n", width,
                   height, app.section, app.tab, int(r.t.act), r.t.i, r.t.lane, box.x, box.y, box.w, box.h,
                   int(t.act), t.i, t.lane);
        CHECK(t == r.t);
    }
}
static void click(Action act, int i = -1) {
    Region hit;
    for (auto r : app.regions)
        if (r.t.act == act && r.t.i == i) {
            hit = r;
            break;
        }
    CHECK(hit.t.act == act);
    LPARAM xy =
        MAKELPARAM(app.px(app.rail + hit.rect.x + hit.rect.w / 2), app.px(hit.rect.y + hit.rect.h / 2));
    SendMessageW(app.current(), WM_LBUTTONDOWN, MK_LBUTTON, xy);
    SendMessageW(app.current(), WM_LBUTTONUP, 0, xy);
}
#include "history_tests.hpp"
#include "settings_tests.hpp"
#include "toolbox_tests.hpp"
#include "next_tests.hpp"
#include "beta2_tests.hpp"
#include "ui3_tests.hpp"
#include "tour_tests.hpp"
#include "stress_tests.hpp"
// Fictional entries for a reproducible preview. Resolve installed icons only, never launch the programs.
static void previewGrid() {
    app.model = Model{};
    app.model.demo = true;
    auto sample = [&](const Str& display, const Str& path, Source src, bool enabled) {
        app.model.db.entries.push_back(
            {src, display, executable(path), display, L"", enabled ? Approval{} : Approval{}.flip()});
    };
    sample(L"OneDrive", L"%ProgramFiles%\\Microsoft OneDrive\\OneDrive.exe", User, true);
    sample(L"Google Chrome", L"%ProgramFiles%\\Google\\Chrome\\Application\\chrome.exe", Personal, false);
    sample(L"OneNote", L"%ProgramFiles%\\Microsoft Office\\root\\Office16\\ONENOTE.EXE", User, true);
    sample(L"文件资源管理器", L"%SystemRoot%\\explorer.exe", Personal, true);
    sample(L"Microsoft Edge", L"%ProgramFiles(x86)%\\Microsoft\\Edge\\Application\\msedge.exe", Machine,
           false);
    sample(L"Excel", L"%ProgramFiles%\\Microsoft Office\\root\\Office16\\EXCEL.EXE", Personal, false);
    sample(L"记事本", L"%SystemRoot%\\System32\\notepad.exe", User, true);
    sample(L"远程桌面连接", L"%SystemRoot%\\system32\\mstsc.exe", Shared, false);
    sample(L"Word", L"%ProgramFiles%\\Microsoft Office\\root\\Office16\\WINWORD.EXE", User, false);
    sample(L"Windows PowerShell", L"%SystemRoot%\\system32\\WindowsPowerShell\\v1.0\\powershell.exe",
           Personal, false);
    sample(L"计算器", L"%SystemRoot%\\System32\\calc.exe", Personal, true);
    sample(L"媒体播放器", L"%ProgramFiles%\\Windows Media Player\\wmplayer.exe", User, false);
    sample(L"PowerPoint", L"%ProgramFiles%\\Microsoft Office\\root\\Office16\\POWERPNT.EXE", User, false);
    sample(L"腾讯会议", L"", User, true);
    sample(L"Steam", L"", User, false);
    sample(L"网易云音乐", L"", User, true);
    sample(L"ChatGPT", L"", User, false);
    sample(L"ima", L"", User, false);
    sample(L"Windows 安全中心", L"", Machine, true);
    sample(L"Intel Graphics Software", L"", Machine, true);
    sample(L"示例启动脚本.cmd", L"", Personal, false);
    app.section = Screen::home;
    app.notify(L"");
    app.read(true);
    for (const auto& entry : app.model.db.entries)
        app.cache.get(entry, false);
    app.opened.fill(false);
    frame(L"Closed.png", 920, 700, 96, false);
    click(Fold, Office);
    CHECK(app.overview() && app.opened[Office]);
    frame(L"StartupTray-Auto.png", 940, 985, 96, false);
    frame(L"Preview-Dark.png", 920, 690, 96, true);
    frame(L"NarrowHome.png", 655, 390, 144, false);
    app.key(VK_ESCAPE, false, false);
    CHECK(app.overview() && !app.anyOpen());
}
static LPARAM xy(Box b) {
    return MAKELPARAM(app.px(app.rail + b.x + b.w / 2), app.px(b.y + b.h / 2));
}
static void dragCard(Box source, Box dest, bool cancel = false) {
    auto h = app.details;
    SendMessageW(h, WM_LBUTTONDOWN, MK_LBUTTON, xy(source));
    SendMessageW(h, WM_MOUSEMOVE, MK_LBUTTON, xy(dest));
    CHECK(app.dragging());
    if (cancel)
        SendMessageW(h, WM_KEYDOWN, VK_ESCAPE, 0);
    SendMessageW(h, WM_LBUTTONUP, 0, xy(dest));
    CHECK(!app.dragging());
}
#include "classification_tests.hpp"
#include "beta5_tests.hpp"
#include "beta8_tests.hpp"
#include "beta10_tests.hpp"
static void ui() {
    seed(app.model);
    CHECK(createUI(GetModuleHandleW(nullptr)));
    CHECK(app.trayIcon != nullptr);
    bool trayOk = app.addTray();
    NOTIFYICONIDENTIFIER id{};
    id.cbSize = sizeof(id);
    id.hWnd = app.host;
    id.uID = 1;
    RECT anchor{};
    const bool located = trayOk && SUCCEEDED(Shell_NotifyIconGetRect(&id, &anchor));
    std::printf("Shell tray API: registration %s, position %s\n", trayOk ? "ok" : "unavailable",
                located ? "ok" : "unavailable");
    if (trayOk) {
        Shell_NotifyIconW(NIM_DELETE, &app.tray);
        app.registered = false;
    }
    KillTimer(app.host, restoreTray);
    iconCacheTests();
    backgroundReadTests();
    // Deliver the same native callbacks to the app without relying on a live Explorer desktop.
    app.registered = true;
    for (UINT action : {UINT(WM_LBUTTONUP), UINT(NIN_SELECT), UINT(NIN_KEYSELECT)}) {
        app.v4 = action != WM_LBUTTONUP;
        app.show(true);
        CHECK(app.overview() && app.rows.size() == 4);
        app.lastClick = 0;
        LPARAM event = app.v4 ? MAKELPARAM(action, 1) : LPARAM(action);
        SendMessageW(app.host, trayMessage, 0, event);
        CHECK(!app.full && app.rows.size() == 4);
    }
    quickCacheTests();
    click(Manage);
    CHECK(app.overview() && app.rows.size() == 4);
    frame(nullptr, 800, 620, 96, false);
    click(Fold, Play);
    CHECK(app.overview() && app.opened[Play] && app.groups[Play].size() == 4);
    SetWindowTextW(app.edit, L"OneDrive");
    CHECK(app.rows.size() == 1 && app.rows[0] == 2);
    SetWindowTextW(app.edit, L"");
    CHECK(app.rows.size() == 4 && app.opened[Play]);
    frame(nullptr, 800, 620, 96, false);
    auto pinList = app.model.pins.ids;
    dragCard(app.groupCard(Play, 3), app.groupCard(Play, 0));
    CHECK(app.groups[Play] == vector<int>({5, 1, 3, 4}) && app.model.pins.ids == pinList);
    frame(nullptr, 800, 620, 96, false);
    click(Undo);
    CHECK(app.groups[Play] == vector<int>({1, 3, 4, 5}));
    frame(nullptr, 800, 620, 120, false);
    dragCard(app.groupCard(Play, 2), app.card(1));
    CHECK(app.rows == vector<int>({0, 4, 1, 2}) && app.model.visible(false).size() == 5);
    frame(nullptr, 800, 620, 120, false);
    dragCard(app.card(1), app.card(3));
    CHECK(app.rows == vector<int>({0, 1, 2, 4}));
    frame(nullptr, 800, 620, 144, true);
    dragCard(app.card(0), app.card(2), true);
    CHECK(app.rows == vector<int>({0, 1, 2, 4}));
    frame(nullptr, 800, 620, 96, true);
    dragCard(app.groupCard(Play, 1), {20, app.groupTop() + app.groupY(Social) - app.offset, 740, 34});
    CHECK(app.groups[Social] == vector<int>({0, 3}) && !app.model.db.entries[3].state.enabled());
    for (int i = 0; i < 3; ++i)
        app.act({Undo});
    CHECK(app.groups[Social] == vector<int>({0}) && app.model.pins.ids == pinList &&
          app.model.history.empty());
    frame(nullptr, 800, 620, 96, false);
    click(Modify, 1);
    CHECK(app.model.db.entries[1].state.enabled());
    app.act({Undo});
    frame(nullptr, 800, 620, 96, false);
    click(FoldAll);
    CHECK(!app.anyOpen());
    frame(nullptr, 655, 390, 144, false);
    click(FoldAll);
    CHECK(app.anyOpen() && app.maxOffset() > 0);
    app.key(VK_NEXT, false, false);
    CHECK(app.offset > 0);
    frame(nullptr, 655, 390, 144, false);
    app.key(VK_ESCAPE, false, false);
    CHECK(!app.anyOpen() && app.offset == 0);
    puts("PASS inline folding, cross-category dragging, pin placement, independent ordering, cancel and "
         "undo.");
    CHECK(app.overview());
    frame(nullptr, 800, 620, 96, false);
    click(OpenGroup, Screen::allApps);
    CHECK(app.full && app.rows.size() == 7);
    frame(nullptr, 800, 620, 96, true);
    click(Back);
    CHECK(!app.full && app.rows.size() == 4);
    app.registered = false;
    puts("PASS simulated tray callbacks and quick-to-details navigation.");
    app.unread.insert(app.model.db.entries[3].id());
    SendMessageW(app.host, trayMessage, 0, MAKELPARAM(NIN_BALLOONUSERCLICK, 1));
    CHECK(app.full && app.section == Screen::recent && app.rows == vector<int>({3}));
    frame(nullptr, 655, 390, 144, false);
    click(MarkRead);
    CHECK(app.overview() && app.unread.empty());
    app.activityWarning = true;
    SendMessageW(app.host, trayMessage, 0, MAKELPARAM(NIN_BALLOONUSERCLICK, 1));
    CHECK(app.workspace() && app.tab == Screen::LogTab && !app.activityWarning);
    app.delayWarning = true;
    SendMessageW(app.host, trayMessage, 0, MAKELPARAM(NIN_BALLOONUSERCLICK, 1));
    CHECK(app.workspace() && app.tab == Screen::DelayTab && !app.delayWarning);
    app.act({OpenGroup, Screen::home});
    app.show(false);
    frame(L"quick.png", 380, 345, 120, false);
    click(Modify, 0);
    CHECK(!app.model.db.entries[0].state.enabled());
    frame(L"quick-dark.png", 380, 345, 144, true);
    click(Undo);
    CHECK(app.model.db.entries[0].state.enabled());
    app.full = true;
    app.section = Screen::allApps;
    app.read(true);
    frame(L"detail.png", 800, 620, 96, false);
    CHECK(app.columns() == 4 && app.lineCount() == 2);
    for (int j = 0; j < 7; ++j) {
        const Box c = app.card(j);
        CHECK(c.y == app.top() + (j / 4) * app.rowH());
        CHECK(c.x == app.card(j % 4).x);
        CHECK(app.hit(c.x + c.w / 2, c.y + c.h / 2) == (Target{Info, j}));
        CHECK(app.hit(c.x + c.w - 22, c.y + 21) == (Target{PinIt, j}));
        if (j < 6)
            CHECK(app.hit(c.x + c.w - 34, c.y + c.h - 22) == (Target{Modify, j}));
        if (j % 4 < 3)
            CHECK(c.x + c.w < app.card(j + 1).x);
    }
    CHECK(app.hit(app.card(7).x + 18, app.card(7).y + 25).act == None);
    click(Modify, 1);
    CHECK(app.model.db.entries[1].state.enabled() && app.model.visible(false).size() == 4);
    frame(nullptr, 800, 620, 96, false);
    click(Undo);
    CHECK(!app.model.db.entries[1].state.enabled());
    frame(nullptr, 800, 620, 96, false);
    click(PinIt, 5);
    CHECK(app.rows[4] == 5 && app.model.visible(false)[4] == 5 && !app.model.db.entries[5].state.enabled());
    frame(nullptr, 800, 620, 96, false);
    click(PinIt, 5);
    CHECK(app.rows[4] == 4 && app.model.visible(false).size() == 4);
    frame(nullptr, 800, 620, 96, false);
    click(PinIt, 4);
    CHECK(app.model.visible(false).size() == 5);
    frame(L"detail-dark.png", 800, 620, 120, true);
    SetWindowTextW(app.edit, L"steam");
    CHECK(app.rows.size() == 2);
    frame(nullptr, 665, 390, 144, false);
    click(Filter, int(Model::Off));
    CHECK(app.rows.size() == 1);
    SetWindowTextW(app.edit, L"");
    CHECK(app.rows.size() == 3);
    app.act({Filter, int(Model::All)});
    CHECK(app.rows.size() == 7);
    frame(nullptr, 665, 390, 96, false);
    app.roll(50);
    CHECK(app.offset == 1 && app.maxOffset() == 1);
    frame(nullptr, 665, 390, 96, false);
    app.key(VK_UP, false, false);
    CHECK(app.focus.i == 4);
    app.key(VK_UP, false, false);
    CHECK(app.focus.i == 0 && app.offset == 0);
    for (int j = 0; j < 3; ++j)
        app.key(VK_RIGHT, false, false);
    CHECK(app.focus.i == 3);
    app.key(VK_DOWN, false, false);
    CHECK(app.focus.i == 6 && app.focus.act == Info && app.offset == 1);
    app.key(VK_LEFT, false, false);
    CHECK(app.focus.i == 5 && app.focus.act == Modify);
    frame(L"narrow.png", 665, 410, 144, true);
    CHECK(app.offset == 0);
    app.model.db.entries.push_back({User, L"Edge", L"C:\\Apps\\Edge.exe", L"Microsoft Edge"});
    for (int j = 0; j < 15; j++) {
        Str name = L"Example Application Long Name " + to_wstring(j);
        app.model.db.entries.push_back({User, name, name, name});
    }
    app.read(true);
    frame(nullptr, 952, 730, 120, false);
    CHECK(app.lineCount() == 6 && app.page == 4 && app.maxOffset() == 2);
    const WPARAM halfNotch = MAKEWPARAM(0, static_cast<WORD>(-WHEEL_DELTA / 2));
    SendMessageW(app.details, WM_MOUSEWHEEL, halfNotch, 0);
    CHECK(app.offset == 0);
    SendMessageW(app.details, WM_MOUSEWHEEL, halfNotch, 0);
    CHECK(app.offset == 1);
    app.key(VK_NEXT, false, false);
    CHECK(app.offset == 2);
    frame(L"many.png", 952, 730, 120, false);
    CHECK(app.hit(app.card(14).x + 10, app.card(14).y + 10).i == 22);
    click(Filter, int(Model::Pinned));
    CHECK(app.rows.size() == 5 && app.offset == 0);
    app.model.db.entries.resize(7);
    app.act({Filter, int(Model::All)});
    puts("PASS four-column card hit regions, pin order, switch, undo, last row, arrow and wheel navigation.");
    DWORD used = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
    for (int i = 0; i < 16; i++)
        frame(nullptr, 800, 620, 96, i % 2);
    CHECK(GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS) <= used + 2);
    std::printf("PASS native windows, keyboard, search, pin, switch, undo, light/dark, scrolling, DPI, GDI "
                "resources (%d checks)\n",
                checks);
    categoryUiTests();
    previewGrid();
    historyUiTests();
    settingsTests();
    sampleSessionTests();
    beta8Ui();
    featureTests();
    nextTests();
    regressionTests();
    shellTests();
    tourTests();
    bench();
    destroyUI();
}
static void privateHive() {
    wchar_t cwd[32768] = {};
    CHECK(GetCurrentDirectoryW(32768, cwd) > 0);
    Str dir =
        Str(cwd) + L"\\fixture-" + to_wstring(GetCurrentProcessId()) + L"-" + to_wstring(GetTickCount64());
    CHECK(CreateDirectoryW(dir.c_str(), nullptr));
    crashLogTests(dir);
    updateTests();
    beta10Tests();
    configTests(dir);
    Str file = dir + L"\\fixture.hiv";
    testFolder = dir + L"\\Links";
    LONG load = RegLoadAppKeyW(file.c_str(), &testRoot, KEY_ALL_ACCESS, REG_PROCESS_APPKEY, 0);
    if (load != ERROR_SUCCESS) {
        std::printf("Private hive not available: %ld. Registry integration test skipped.\n", load);
        testRoot = nullptr;
        testFolder.clear();
        RemoveDirectoryW(dir.c_str());
        return;
    }
    CHECK(testRoot && testRoot != HKEY_CURRENT_USER && testRoot != HKEY_LOCAL_MACHINE);
    {
        Key sample;
        CHECK(RegCreateKeyExW(testRoot, runKey, 0, nullptr, 0, KEY_ALL_ACCESS, nullptr, &sample.h, nullptr) ==
              0);
        const wchar_t command[] = L"\"C:\\Nonexistent\\Sample.exe\" -test";
        CHECK(RegSetValueExW(sample.h, L"Fixture", 0, REG_SZ, (const BYTE*)command, sizeof(command)) == 0);
        {
            Str longName(320, L'X'), longCmd(1600, L'y');
            CHECK(!RegSetValueExW(sample.h, longName.c_str(), 0, REG_SZ,
                                  reinterpret_cast<const BYTE*>(longCmd.c_str()),
                                  DWORD((longCmd.size() + 1) * sizeof(wchar_t))));
            Inventory large;
            scanSource(large, User);
            const auto* longItem = large.find(Entry{User, longName}.id());
            CHECK(!large.incomplete && longItem && longItem->cmd == longCmd);
            CHECK(!RegDeleteValueW(sample.h, longName.c_str()));
            puts("PASS registry retry for a long value name and command.");
        }
        // Real Win32 event delivery on isolated resources only.
        StartupWatcher watcher;
        std::set<Str> alerts;
        CHECK(watcher.watch(User));
        CHECK(watcher.process(alerts) == 0 && alerts.empty());
        int transitionNumber = 0;
        auto changed = [&]() {
            ++transitionNumber;
            DWORD which = WaitForMultipleObjects(watcher.count, watcher.events.data(), FALSE, 2000);
            if (which >= watcher.count)
                std::printf("No change signal on transition %d, wait=%lu\n", transitionNumber, which);
            CHECK(which < watcher.count);
            watcher.signal(which);
            return watcher.process(alerts);
        };
        CHECK(!RegSetValueExW(sample.h, L"NewItem", 0, REG_SZ, (const BYTE*)command, sizeof(command)));
        CHECK(changed() == 1 && alerts.size() == 1);
        const wchar_t updated[] = L"test.exe -updated";
        CHECK(!RegSetValueExW(sample.h, L"NewItem", 0, REG_SZ, (const BYTE*)updated, sizeof(updated)));
        CHECK(changed() == 0 && alerts.size() == 1);
        CHECK(!RegDeleteValueW(sample.h, L"NewItem"));
        CHECK(changed() == 0 && alerts.empty());
        auto pending = watcher.sources[User].event;
        CHECK(!watcher.watch(Personal));
        CHECK(CreateDirectoryW(testFolder.c_str(), nullptr));
        watcher.retrySource(User);
        watcher.retrySource(Personal);
        CHECK(watcher.sources[User].event == pending && watcher.sources[Personal].event &&
              watcher.count == 2);
        puts("PASS restored missing subscription while preserving healthy watch.");
        Str marker = testFolder + L"\\test.txt";
        HANDLE temp = CreateFileW(marker.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                                  FILE_ATTRIBUTE_NORMAL, nullptr);
        CHECK(temp != INVALID_HANDLE_VALUE);
        CloseHandle(temp);
        CHECK(changed() == 1 && alerts.size() == 1);
        CHECK(DeleteFileW(marker.c_str()));
        CHECK(changed() == 0 && alerts.empty());
        watcher.stop();
        CHECK(watcher.count == 0);
        puts("PASS registry and folder change events, quiet initial scan, deduplication and removal.");
        Inventory db;
        scanSource(db, User);
        CHECK(db.entries.size() == 1);
        Model m;
        CHECK(m.journal.start(dir + L"\\test-history.dat"));
        auto e = db.entries[0];
        m.db = db;
        CHECK(e.state == Approval{});
        CHECK(!m.toggle(nullptr, e));
        // Exercise actual re-enable notifications in the private hive.
        watcher.perUser.start(User);
        watcher.rebuild();
        CHECK(watcher.approvalCount() == 1 && watcher.sourceCount() == 0);
        auto off = getApproval(User, e.name);
        CHECK(off.known() && !off.enabled() && off.bytes[0] == 3);
        CHECK(m.toggle(nullptr, e) == ERROR_REVISION_MISMATCH);
        CHECK(!m.undo(nullptr));
        CHECK(getApproval(User, e.name) == Approval{});
        CHECK(changed() == 0 && watcher.approvalCount() == 1);
        watcher.stop();
        puts("PASS private StartupApproved event after undo, re-arm and shutdown.");
        historyRestoreTests(m, e, off, sample.h);
        e.state = getApproval(User, e.name);
        CHECK(!writeApproval(e, off));
        e.state = off;
        auto on = off.flip();
        CHECK(!writeApproval(e, on) && getApproval(User, e.name) == on);
        CHECK(!writeApproval(Entry{User, e.name, e.cmd, e.display, e.stamp, on}, off));
        CHECK(getApproval(User, e.name) == off);
        wchar_t cmd[128] = {};
        DWORD sz = sizeof(cmd);
        CHECK(!RegQueryValueExW(sample.h, e.name.c_str(), nullptr, nullptr, (BYTE*)cmd, &sz));
        CHECK(Str(cmd) == command);
        CHECK(getApproval(Personal, e.name) == Approval{});
        DWORD add = m.addShortcut(nullptr, exePath());
        std::printf("Private shortcut result %lu\n", add);
        CHECK(add == 0);
        Inventory links;
        scanSource(links, Personal);
        CHECK(links.entries.size() == 1);
        CHECK(hasTrayLogin(links));
        links.entries[0].state = Approval{}.flip();
        CHECK(!hasTrayLogin(links));
        links.entries[0].state = Approval{};
        auto link = links.entries[0];
        CHECK(lower(shortcutTarget(link.cmd)) == lower(exePath()));
        IdentityCache localCache;
        localCache.populate(links);
        auto& linked = links.entries.front();
        CHECK(lower(linked.identity.target) == lower(exePath()));
        CHECK(linked.identity.product == L"StartupTray");
        CHECK(classify(linked).group == Utility);
        linked.name = L"Custom label.lnk";
        linked.identity.product.clear();
        localCache.populate(links);
        CHECK(linked.identity.product == L"StartupTray" && classify(linked).group == Utility);
        linked.name = link.name;
        localCache.populate(links, nullptr, true);
        CHECK(localCache.links.size() == 1);
        auto& cached = localCache.links.at(link.cmd);
        CHECK(!cached.content.empty());
        cached.target = L"stale.exe";
        cached.content[0] ^= 1;
        localCache.populate(links, nullptr, true);
        CHECK(lower(linked.identity.target) == lower(exePath()));
        localCache.links.at(link.cmd).target = L"stale.exe";
        localCache.populate(links);
        CHECK(lower(linked.identity.target) == lower(exePath()));
        puts("PASS local shortcut target, embedded product information and metadata cache.");
        CHECK(m.addShortcut(nullptr, exePath()) == ERROR_ALREADY_EXISTS);
        m.db = links;
        CHECK(!m.toggle(nullptr, link) && !getApproval(Personal, link.name).enabled());
        CHECK(!m.undo(nullptr) && getApproval(Personal, link.name) == Approval{});
        CHECK(!m.undo(nullptr) && GetFileAttributesW(link.cmd.c_str()) == INVALID_FILE_ATTRIBUTES);
        historyShortcutTests(m, dir);
    }
    CHECK(RegCloseKey(testRoot) == ERROR_SUCCESS);
    testRoot = nullptr;
    CHECK(DeleteFileW((dir + L"\\test-history.dat").c_str()));
    RemoveDirectoryW(testFolder.c_str());
    testFolder.clear();
    for (auto suffix : {L"", L".LOG1", L".LOG2"})
        DeleteFileW((file + suffix).c_str());
    RemoveDirectoryW(dir.c_str());
    puts("PASS Windows private registry round trip, stale edit rejection, command preservation, shortcut "
         "creation and undo.");
}
static void liveReadOnly() {
    auto db = scan();
    IdentityCache metadata;
    metadata.populate(db);
    std::array<int, BuiltinCount> counts{};
    for (auto& e : db.entries)
        ++counts[classify(e).group];
    std::printf("Current readable category counts (office, social, AI, cloud, web, games, media, tools, "
                "security, system, unknown):");
    for (int n : counts)
        std::printf(" %d", n);
    std::puts("");
    for (const auto& warning : db.issues) {
        auto pos = warning.find_last_of(L'(');
        std::printf("Read-only scan warning mask %lu, code %ls\n", db.incomplete,
                    pos == Str::npos ? L"unknown" : warning.c_str() + pos);
    }
    int knownCount = 0, thumbs = 0;
    IconCache icons;
    for (auto& e : db.entries) {
        knownCount += e.state.known();
        if (icons.get(e, false).icon)
            thumbs++;
    }
    std::printf(
        "Read-only real inventory: %llu entries, %d recognized states, %d icons, %llu source warnings\n",
        (unsigned long long)db.entries.size(), knownCount, thumbs, (unsigned long long)db.issues.size());
}
int wmain(int argc, wchar_t** argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc == 2 && Str(argv[1]) == FolderProbe::option)
        return FolderProbe::send();
    if (argc == 2 && Str(argv[1]) == L"--benchmark") {
        liveBenchmark();
        return 0;
    }
    HRESULT co = OleInitialize(nullptr);
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR token = 0;
    CHECK(Gdiplus::GdiplusStartup(&token, &input, nullptr) == Gdiplus::Ok);

    if (argc == 2 && Str(argv[1]) == L"--stress") {
        stressTest();
        Gdiplus::GdiplusShutdown(token);
        if (SUCCEEDED(co))
            OleUninitialize();
        return 0;
    }
    {
        FolderProbe::Packet invalid{};
        CHECK(!FolderProbe::accept(invalid));
        if (FolderProbe::load()) {
            for (size_t i = 0; i < startupPaths.size(); ++i)
                CHECK(startupPaths[i] == shellPath(*startupIds[i]));
            puts("PASS isolated Windows folder query matches direct shell resolution.");
        } else
            puts("Windows folder probe unavailable, using system path fallback.");
        startupPaths = {};
    }
    {
        const auto current = Installer::current();
        const auto newer = Version::parse("v1.0.0");
        CHECK(Installer::filename(current) == L"StartupTray-v0.9.13-RC2-Setup-x64.msi");
        CHECK(Installer::filename(newer) == L"StartupTray-v1.0.0-Setup-x64.msi");
        CHECK(Installer::filename(Version::parse("v1.1.1-beta.5")) ==
              L"StartupTray-v1.1.1-Beta5-Setup-x64.msi");
        CHECK(Installer::filename(Version::parse("v1.2.3/evil")).empty());
        CHECK(Installer::upgrade(newer) && !Installer::upgrade(current));
        CHECK(!Installer::upgrade(Version::parse("0.9.13-rc.3")));
        CHECK(!Installer::upgrade(Version::parse("0.9.12-rc.1")));
        CHECK(!Installer::upgrade(Version::parse("256.0.0")));
        std::string hash = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
        std::string manifest = hash + "  StartupTray-v1.0.0-Setup-x64.msi\r\n";
        auto name = Installer::filename(newer);
        Str expected(hash.begin(), hash.end());
        CHECK(Installer::sha("abc", 3) == expected && Installer::expected(manifest, name) == expected);
        CHECK(Installer::expected(manifest + manifest, name).empty());
        CHECK(Installer::expected(manifest, L"setup.msi").empty());
        CHECK(Installer::expected("g" + manifest.substr(1), name).empty());
        CHECK(!Installer::sameSigner({}, {}));
        CHECK(!Installer::sameSigner(expected, Str(64, L'a')));
        CHECK(Installer::sameSigner(expected, expected));
        Installer bad(newer);
        bad.inspect("abd", expected);
        CHECK(bad.status == Installer::Corrupt && !bad.launch());
        Installer unsignedFile(newer);
        unsignedFile.inspect("abc", expected);
        CHECK(unsignedFile.status == Installer::Untrusted && !unsignedFile.launch());
        Client bg;
        bg.full = true;
        bg.section = Screen::home;
        for (auto code : {Installer::Network, Installer::Corrupt, Installer::Untrusted,
                          Installer::NotInstalled, Installer::WrongProduct, Installer::Ready}) {
            auto job = std::make_shared<Installer>(newer);
            job->status = code;
            bg.updateStatus = Screen::UpdateStatus::Downloading;
            bg.updateCheck.state = job;
            bg.updateCheck.handle = CreateEventW(nullptr, TRUE, TRUE, nullptr);
            CHECK(bg.updateCheck.handle);
            bg.checkFinished();
            CHECK(!bg.updateCheck.handle && !bg.updateCheck.state && !bg.updateSummary().empty());
            CHECK(bg.updateStatus == (code == Installer::Ready ? Screen::UpdateStatus::Verified
                                                               : Screen::UpdateStatus::Blocked));
            CHECK(!job->launch());
        }
        puts("PASS MSI origin, hash, version, untrusted signature rejection and background results.");
    }
    logic();
    classificationTests();
    historyCodecTests();
    ui();
    privateHive();
    liveReadOnly();
    Gdiplus::GdiplusShutdown(token);
    if (SUCCEEDED(co))
        OleUninitialize();
    std::printf("Tests complete (%d checks). No system startup entries written.\n", checks);
    return 0;
}
