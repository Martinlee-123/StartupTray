#include "controller.hpp"
#include "demo.hpp"
#include "diagnostics.hpp"
#include "folder_probe.hpp"

namespace st {
Client app;
struct CommonControls {
    HMODULE lib = LoadLibraryExW(L"comctl32.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    decltype(&InitCommonControlsEx) init = systemExport<decltype(init)>(lib, "InitCommonControlsEx");
    decltype(&SetWindowSubclass) subclass = systemExport<decltype(subclass)>(lib, "SetWindowSubclass");
    decltype(&DefSubclassProc) next = systemExport<decltype(next)>(lib, "DefSubclassProc");
};
CommonControls& controls() {
    static CommonControls api;
    return api;
}

LRESULT CALLBACK editProc(HWND hwnd, UINT msg, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR) {
    if (msg == WM_KEYDOWN && (w == 'H' || w == 'L' || w == 'T' || w == VK_OEM_COMMA) &&
        GetKeyState(VK_CONTROL) < 0) {
        SetFocus(app.details);
        if (w == 'L')
            app.act({Desk, Screen::LogTab});
        else
            app.act({w == 'H' ? HistoryPage : w == 'T' ? Desk : SettingsPage});
        return 0;
    }
    if (msg == WM_KEYDOWN &&
        (w == VK_F1 || w == VK_ESCAPE || w == VK_F5 || w == VK_TAB || w == VK_RETURN || w == VK_DOWN)) {
        if (w == VK_TAB || w == VK_RETURN || w == VK_DOWN)
            SetFocus(app.details);
        app.key(w == VK_RETURN ? VK_DOWN : UINT(w), false, (GetKeyState(VK_SHIFT) & 0x8000) != 0);
        return 0;
    }
    if (msg == WM_CHAR && (w == VK_RETURN || w == VK_ESCAPE || w == VK_TAB))
        return 0;
    if (msg == WM_SETFOCUS || msg == WM_KILLFOCUS)
        app.invalidate();
    return controls().next(hwnd, msg, w, l);
}

void render(HWND wnd, HDC out) {
    RECT r;
    GetClientRect(wnd, &r);
    if (!r.right || !r.bottom)
        return;
    HDC tmp = CreateCompatibleDC(out);
    HBITMAP bmp = CreateCompatibleBitmap(out, r.right, r.bottom);
    HGDIOBJ before = SelectObject(tmp, bmp);
    {
        Canvas canvas(tmp, app.dpi);
        app.paint(canvas);
    }
    BitBlt(out, 0, 0, r.right, r.bottom, tmp, 0, 0, SRCCOPY);
    SelectObject(tmp, before);
    DeleteObject(bmp);
    DeleteDC(tmp);
}

LRESULT CALLBACK panel(HWND h, UINT msg, WPARAM w, LPARAM l) {
    const bool active = h == app.current(), detail = h == app.details;
    switch (msg) {
    case WM_GETMINMAXINFO: {
        auto m = reinterpret_cast<MINMAXINFO*>(l);
        int dpi = GetDpiForWindow(h);
        if (GetWindowLongPtrW(h, GWL_STYLE) & WS_THICKFRAME) {
            m->ptMinTrackSize = {MulDiv(670, dpi, 96), MulDiv(440, dpi, 96)};
        }
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        if (active)
            render(h, dc);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_PRINTCLIENT:
        if (active)
            render(h, HDC(w));
        return 0;
    case WM_SIZE:
        if (active && w != SIZE_MINIMIZED) {
            app.layout(app.dip(LOWORD(l)), app.dip(HIWORD(l)));
            app.invalidate();
        }
        return 0;
    case WM_DPICHANGED:
        if (active) {
            app.dpi = LOWORD(w);
            if (detail)
                app.resetEditFont();
            auto rc = reinterpret_cast<RECT*>(l);
            SetWindowPos(h, nullptr, rc->left, rc->top, rc->right - rc->left, rc->bottom - rc->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
        }
        return 0;
    case WM_COMMAND:
        if ((HWND)l == app.edit && HIWORD(w) == EN_CHANGE && active && detail && !app.touring()) {
            wchar_t s[513] = {};
            GetWindowTextW(app.edit, s, 513);
            if (app.overview() && *s)
                app.model.filter = Model::All;
            app.query = s;
            app.offset = 0;
            app.updateRows();
        }
        return 0;
    case WM_CTLCOLOREDIT: {
        HDC dc = HDC(w);
        auto p = theme(app.dark, app.preferences.value.accent);
        SetBkColor(dc, p.surface);
        SetTextColor(dc, p.ink);
        return LRESULT(app.editBrush);
    }
    case WM_ACTIVATE:
        if (active && LOWORD(w) == WA_INACTIVE && app.dragging())
            app.cancelMove();
        if (active && !app.busy && !app.showing && IsWindowVisible(h)) {
            if (LOWORD(w) == WA_INACTIVE && !detail && app.registered) {
                app.lostAt = GetTickCount64();
                app.hide();
            } else if (LOWORD(w) != WA_INACTIVE && detail) {
                app.read();
                app.notify(L"");
            }
        }
        break;
    case WM_SETFOCUS:
        if (active)
            app.invalidate();
        break;
    case WM_MOUSEWHEEL:
        if (active && !app.busy && !app.touring()) {
            app.wheelDelta += GET_WHEEL_DELTA_WPARAM(w);
            app.roll(app.offset -
                     app.wheelDelta / WHEEL_DELTA * (app.overview() ? app.groupStep() : (detail ? 1 : 2)));
            app.wheelDelta %= WHEEL_DELTA;
        }
        return 0;
    case WM_TIMER:
        if (active && detail && w == Screen::dragTimer)
            app.autoScroll();
        return 0;
    case WM_CONTEXTMENU:
        if (app.dragging() || app.touring())
            return 0;
        if (active && detail && HWND(w) == h && !app.busy) {
            POINT pt = {GET_X_LPARAM(l), GET_Y_LPARAM(l)};
            Target t;
            if (pt.x == -1 && pt.y == -1) {
                t = app.focus;
                for (const auto& r : app.regions)
                    if (r.t == t) {
                        pt = {app.px(app.rail + r.rect.x + r.rect.w / 2), app.px(r.rect.y + r.rect.h / 2)};
                        ClientToScreen(h, &pt);
                        break;
                    }
            } else {
                auto hitPoint = pt;
                ScreenToClient(h, &hitPoint);
                t = app.hit(app.dip(hitPoint.x) - app.rail, app.dip(hitPoint.y));
            }
            if (t.act == Info || t.act == Modify || t.act == PinIt)
                app.editGroup(t.i, pt);
            else if (t.act == Fold)
                app.manageGroup(t.i, pt);
            return 0;
        }
        break;
    case WM_MOUSEMOVE:
    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP: {
        if (!active || app.busy)
            return 0;
        int x = app.dip(GET_X_LPARAM(l)) - app.rail, y = app.dip(GET_Y_LPARAM(l));
        auto at = app.hit(x, y);
        if (msg == WM_LBUTTONUP && app.dragging()) {
            app.finishMove(x, y);
            return 0;
        }
        if (msg == WM_MOUSEMOVE) {
            if (detail && (app.overview() || app.pinnedGrid()) && (w & MK_LBUTTON) &&
                (app.dragging() || (app.pressed.act == Info &&
                                    (std::abs(x - app.downX) >= 5 || std::abs(y - app.downY) >= 5)))) {
                app.trackMove(x, y);
                return 0;
            }
            if (app.drag >= 0) {
                int n = app.maxOffset();
                if (n > 0)
                    app.roll(MulDiv(y - app.scrollStart() - 3 - app.drag, n, app.scrollSpan));
                return 0;
            }
            TRACKMOUSEEVENT t = {sizeof(t), TME_LEAVE, h, 0};
            TrackMouseEvent(&t);
            if (app.hover != at) {
                app.hover = at;
                app.invalidate();
            }
            SetCursor(LoadCursorW(nullptr, at.act == None || at.act == Scroll ? IDC_ARROW : IDC_HAND));
        } else if (msg == WM_LBUTTONDOWN) {
            SetFocus(h);
            app.focus = {};
            if (at.act == Scroll) {
                if (y >= app.scrollY && y < app.scrollY + app.scrollH) {
                    app.drag = y - app.scrollY;
                    SetCapture(h);
                } else
                    app.roll(app.offset + (y > app.scrollY ? app.scrollPage() : -app.scrollPage()));
            } else if (at.act != None) {
                app.downX = x;
                app.downY = y;
                app.pressed = at;
                SetCapture(h);
            } else if (!detail && y < 48) {
                SendMessageW(h, WM_NCLBUTTONDOWN, HTCAPTION, 0);
            } else if (detail && !app.specialPage() && !app.touring() && app.searchBox().contains(x, y))
                SetFocus(app.edit);
            app.invalidate();
        } else {
            auto was = app.pressed;
            app.pressed = {};
            app.drag = -1;
            if (GetCapture() == h)
                ReleaseCapture();
            if (at == was && at.act != None)
                app.act(at);
        }
        return 0;
    }
    case WM_CAPTURECHANGED:
        if (active) {
            app.resetDrag();
            app.invalidate();
        }
        return 0;
    case WM_CANCELMODE:
        if (active)
            app.cancelMove();
        return 0;
    case WM_MOUSELEAVE:
        app.hover = {};
        if (active)
            app.invalidate();
        return 0;
    case WM_KEYDOWN:
        if (active && app.touring() && (l & (LPARAM(1) << 30)))
            return 0;
        if (active && (w == VK_UP || w == VK_DOWN || w == VK_LEFT || w == VK_RIGHT || w == VK_PRIOR ||
                       w == VK_NEXT || !(l & (LPARAM(1) << 30))))
            app.key(UINT(w), GetKeyState(VK_CONTROL) < 0, GetKeyState(VK_SHIFT) < 0);
        return 0;
    case WM_DROPFILES: {
        auto d = (HDROP)w;
        wchar_t p[32768] = {};
        if (DragQueryFileW(d, 0xffffffff, nullptr, 0) == 1)
            DragQueryFileW(d, 0, p, 32768);
        DragFinish(d);
        if (!active || !detail || app.busy)
            return 0;
        if (app.specialPage() || app.touring())
            return 0;
        if (p[0])
            app.act({Choose}, p);
        else
            app.notify(tr(L"请每次拖入一个 .exe 文件", L"Drop one .exe file at a time"), true);
        return 0;
    }
    case WM_CLOSE:
        if (active && !app.busy)
            app.hide();
        return 0;
    default:
        break;
    }
    return DefWindowProcW(h, msg, w, l);
}
LRESULT CALLBACK receiver(HWND h, UINT msg, WPARAM w, LPARAM l) {
    if (msg == app.restarted && app.restarted && !app.model.demo) {
        app.tries = 0;
        if (!app.addTray() && !IsWindowVisible(app.current()))
            app.show(true);
        return 0;
    }
    switch (msg) {
    case trayMessage: {
        if (app.busy)
            return 0;
        UINT action = app.v4 ? LOWORD(l) : UINT(l);
        if (action == NIN_BALLOONUSERCLICK) {
            app.show(true, false);
            if (app.delayWarning) {
                app.delayWarning = false;
                app.act({Desk, Screen::DelayTab});
            } else if (app.activityWarning) {
                app.activityWarning = false;
                app.act({Desk, Screen::LogTab});
            } else
                app.act({ReviewNew});
            return 0;
        }
        // Handle either mouse notification. Some shells send both for a single click.
        if (action == WM_LBUTTONUP || (app.v4 && (action == NIN_SELECT || action == NIN_KEYSELECT))) {
            auto time = GetTickCount64();
            if (app.lastClick && time - app.lastClick < 200)
                return 0;
            app.lastClick = time;
            if (!app.full && IsWindowVisible(app.quick))
                app.hide();
            else if (action == NIN_KEYSELECT || !app.lostAt || time - app.lostAt > 220)
                app.show(false);
        } else if ((app.v4 && action == WM_CONTEXTMENU) || (!app.v4 && action == WM_RBUTTONUP))
            app.menu(true);
        return 0;
    }
    case Client::pinDetailsMessage:
        app.finishPinDetails();
        return 0;
    case showMessage:
        app.show(w != 0 || !app.registered);
        return 0;
    case WM_DISPLAYCHANGE:
    case WM_FONTCHANGE:
    case WM_SETTINGCHANGE:
        if (msg == WM_SETTINGCHANGE)
            startupPaths = {};
        [[fallthrough]];
    case WM_THEMECHANGED:
        app.snapshot.clear();
        app.applyTheme(app.night());
        return 0;
    case WM_HOTKEY:
        if (!app.busy && app.hotkey.live && int(w) == app.hotkey.live) {
            if (!app.full && IsWindowVisible(app.quick) && app.registered)
                app.hide();
            else
                app.show(false);
        }
        return 0;
    case WM_TIMER:
        if (w == UpdateCheck::timer) {
            app.checkFinished();
            return 0;
        }
        if (w == Client::pinPoll) {
            KillTimer(h, Client::pinPoll);
            app.finishPinDetails();
            return 0;
        }
        if (w == Screen::expireQuick) {
            KillTimer(h, Screen::expireQuick);
            app.expirePanelCache();
            return 0;
        }
        if (w == Screen::motionId) {
            if (app.progress() >= 1)
                app.finishMotion();
            else if (app.fade)
                SetLayeredWindowAttributes(
                    app.quick, 0, BYTE(124 + (app.preferences.value.glass ? 117 : 131) * app.progress()),
                    LWA_ALPHA);
            else
                app.invalidate();
        }
        if (w == Client::usageTimer)
            app.sampleLogin();
        if (w == Client::delayTimer)
            app.wakeDelays();
        if (w == Client::noticeDelay) {
            KillTimer(h, Client::noticeDelay);
            app.checkForNew();
        }
        if (w == resetNotice)
            app.notify(L"");
        if (w == restoreTray && !app.registered)
            app.addTray();
        return 0;
    case WM_QUERYENDSESSION:
        return TRUE;
    case WM_ENDSESSION:
        if (w)
            PostQuitMessage(0);
        return 0;
    case WM_CLOSE:
        if (!app.busy)
            PostQuitMessage(0);
        return 0;
    default:
        break;
    }
    return DefWindowProcW(h, msg, w, l);
}

// The notification icon and event listeners need no visible controls or graphics engine.
static ULONG_PTR panelToken = 0;
static HRESULT apartment = E_FAIL;
void needApartment() {
    if (FAILED(apartment))
        apartment = OleInitialize(nullptr);
}
bool createUI(HINSTANCE inst, bool trayOnly = false) {
    app.inst = inst;
    app.restarted = RegisterWindowMessageW(L"TaskbarCreated");

    WNDCLASSEXW wc{sizeof(wc)};
    wc.hInstance = inst;
    wc.lpszClassName = app.preview() ? L"StartupTray.SampleHost" : hostName;
    wc.lpfnWndProc = receiver;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    if (!RegisterClassExW(&wc))
        return false;
    app.host = CreateWindowExW(WS_EX_TOOLWINDOW, wc.lpszClassName, appName, WS_POPUP, 0, 0, 0, 0, nullptr,
                               nullptr, inst, nullptr);
    if (!app.host)
        return false;
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    wc.hIconSm = (HICON)LoadImageW(inst, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON),
                                   GetSystemMetrics(SM_CYSMICON), LR_SHARED);
    wc.lpszClassName = className;
    wc.lpfnWndProc = panel;
    wc.style = CS_DBLCLKS;
    if (!RegisterClassExW(&wc))
        return false;
    app.trayIcon = wc.hIconSm ? wc.hIconSm : wc.hIcon;
    return trayOnly || ensurePanels();
}
bool ensurePanels(bool detailed) {
    if (app.edit || (!detailed && app.quick))
        return true;
    needApartment();
    if (!panelToken) {
        Gdiplus::GdiplusStartupInput input;
        if (Gdiplus::GdiplusStartup(&panelToken, &input, nullptr) != Gdiplus::Ok)
            return false;
    }
    HINSTANCE inst = app.inst;
    DWORD radius = 2;
    if (!app.quick) {
        app.quick =
            CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, className, tr(L"开机自启动", L"StartupTray"),
                            WS_POPUP | WS_BORDER, 0, 0, 382, 340, nullptr, nullptr, inst, nullptr);
        if (!app.quick)
            return false;
        setDwmAttribute(app.quick, 33, &radius, sizeof(radius));
    }
    if (!detailed)
        return true;
    INITCOMMONCONTROLSEX icc = {sizeof(icc), ICC_STANDARD_CLASSES | ICC_HOTKEY_CLASS};
    if (!controls().init || !controls().subclass || !controls().next || !controls().init(&icc))
        return false;
    POINT cur = {};
    GetCursorPos(&cur);
    auto m = MonitorFromPoint(cur, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi = {sizeof(mi)};
    GetMonitorInfoW(m, &mi);
    RECT a = mi.rcWork;
    const int d = effectiveDpi(m);
    int width = std::min<int>(MulDiv(1116, d, 96), a.right - a.left - 24);
    int height = std::min<int>(MulDiv(824, d, 96), a.bottom - a.top - 24);
    app.details =
        CreateWindowExW(WS_EX_APPWINDOW, className,
                        tr(L"StartupTray RC 2   ·   详细管理", L"StartupTray RC 2   ·   Startup apps"),
                        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, (a.right + a.left - width) / 2,
                        (a.top + a.bottom - height) / 2, width, height, nullptr, nullptr, inst, nullptr);
    if (!app.quick || !app.details)
        return false;
    setDwmAttribute(app.details, 33, &radius, sizeof(radius));
    app.applyTheme(app.night());
    app.edit = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | WS_TABSTOP, 0, 0, 5,
                               20, app.details, HMENU(18), inst, nullptr);
    if (!app.edit)
        return false;
    if (!controls().subclass(app.edit, editProc, 1, 0))
        return false;
    SendMessageW(app.edit, EM_SETLIMITTEXT, 512, 0);
    SendMessageW(app.edit, EM_SETCUEBANNER, TRUE,
                 LPARAM(tr(L"应用、拼音首字母或路径", L"Apps, initials or paths")));
    if (!app.model.demo)
        DragAcceptFiles(app.details, TRUE);
    return true;
}
void destroyUI() {
    app.pinRead.discard();
    app.updateCheck.close();
    app.hotkey.stop();
    if (app.registered)
        Shell_NotifyIconW(NIM_DELETE, &app.tray);
    if (app.details)
        DestroyWindow(app.details);
    if (app.quick)
        DestroyWindow(app.quick);
    if (app.host)
        DestroyWindow(app.host);
    if (app.editFont)
        DeleteObject(app.editFont);
    if (app.editBrush)
        DeleteObject(app.editBrush);
    app.snapshot.clear();
    app.cache.images.clear();
    if (panelToken) {
        Gdiplus::GdiplusShutdown(panelToken);
        panelToken = 0;
    }
    if (SUCCEEDED(apartment)) {
        OleUninitialize();
        apartment = E_FAIL;
    }
}
int run(HINSTANCE inst, const vector<Str>& args) {
    if (args.size() > 1 && args[1] == L"--machine") {
        if (args.size() != 6 || (args[5] != L"zh" && args[5] != L"en"))
            return ERROR_INVALID_PARAMETER;
        useEnglish = args[5] == L"en";
        needApartment();
        return int(machineOperation(args[2], args[3], args[4]));
    }
    if (args.size() == 2 && args[1] == FolderProbe::option)
        return FolderProbe::send();
    if (args.size() == 2 && args[1] == L"--tray")
        FolderProbe::load();
    const bool preview = args.size() >= 2 && !_wcsicmp(args[1].c_str(), L"--demo");
    if (args.size() > 1 && !preview && args[1] != L"--details" && args[1] != L"--tray")
        return ERROR_INVALID_PARAMETER;
    if (preview) {
        sampleApps(app.model);
        app.opened[Office] = true;
        app.reminders = false;
        app.unread.insert(app.model.db.entries[9].id());
    } else
        app.preferences.load();
    useEnglish = app.preferences.value.english();
    useTraditional = app.preferences.value.traditional();
    bool detail = args.size() > 1 ? args[1] == L"--details" : app.preferences.value.openManager;
    HANDLE lock = nullptr;
    while (!preview) {
        lock = CreateMutexW(nullptr, FALSE, L"Local\\StartupTray.2026.1.Main");
        if (!lock || GetLastError() != ERROR_ALREADY_EXISTS)
            break;
        bool oldVersion = false;
        for (int k = 0; k < 20; k++) {
            if (HWND prev = FindWindowW(hostName, appName)) {
                if (!GetPropW(prev, L"StartupTray.RC2")) {
                    oldVersion = true;
                    break;
                }
                DWORD pid = 0;
                GetWindowThreadProcessId(prev, &pid);
                AllowSetForegroundWindow(pid);
                PostMessageW(prev, showMessage, detail, 0);
                break;
            }
            Sleep(50);
        }
        CloseHandle(lock);
        if (!oldVersion || (args.size() > 1 && args[1] == L"--tray"))
            return 0;
        if (MessageBoxW(
                nullptr,
                tr(L"旧版仍在运行。请右键单击旧版托盘图标，选择「退出 "
                   L"StartupTray」，再点击「重试」打开新版。\n\n置顶设置会保留，退出后旧版的撤销记录会清空。",
                   L"An earlier version is running. Right-click its tray icon, choose Exit StartupTray, then "
                   L"click Retry.\n\nYour pins will be kept. Exiting clears the previous session's undo "
                   L"stack."),
                tr(L"StartupTray · 切换版本", L"StartupTray · Switch versions"),
                MB_ICONINFORMATION | MB_RETRYCANCEL) != IDRETRY)
            return 0;
    }
    if (!preview) {
        CrashLog::install();
        app.model.journal.start();
        app.model.pins.start();
        app.model.pinError = !app.model.pins.load();
        app.model.assignments.start(L"categories.dat");
        app.model.categoryError = !app.model.assignments.load();
    }
    bool trayOnly = !preview && args.size() >= 2 && args[1] == L"--tray";
    if (!createUI(inst, !preview)) {
        MessageBoxW(nullptr,
                    tr(L"无法创建窗口，请检查当前桌面环境。",
                       L"Could not open the window. Check your desktop session."),
                    appName, MB_OK | MB_ICONERROR);
        destroyUI();
        if (lock)
            CloseHandle(lock);
        return 1;
    }
    app.initDesk(trayOnly && args.size() == 2);
    if (preview) {
        app.localize();
        app.show(true);
    } else {
        SetPropW(app.host, L"StartupTray.CardView", reinterpret_cast<HANDLE>(1));
        SetPropW(app.host, L"StartupTray.GroupView", reinterpret_cast<HANDLE>(1));
        SetPropW(app.host, L"StartupTray.InlineGroups", reinterpret_cast<HANDLE>(1));
        SetPropW(app.host, L"StartupTray.AutoGroups", reinterpret_cast<HANDLE>(1));
        SetPropW(app.host, L"StartupTray.Recovery", reinterpret_cast<HANDLE>(1));
        SetPropW(app.host, L"StartupTray.Guided4", reinterpret_cast<HANDLE>(1));
        SetPropW(app.host, L"StartupTray.Fast5", reinterpret_cast<HANDLE>(1));
        SetPropW(app.host, L"StartupTray.Beta8", reinterpret_cast<HANDLE>(1));
        SetPropW(app.host, L"StartupTray.Beta10", reinterpret_cast<HANDLE>(1));
        SetPropW(app.host, L"StartupTray.RC2", reinterpret_cast<HANDLE>(1));
        SetPropW(app.host, L"StartupTray.RC1", reinterpret_cast<HANDLE>(1));
        SetPropW(app.host, L"StartupTray.Visual3", reinterpret_cast<HANDLE>(1));
        SetPropW(app.host, L"StartupTray.Activity", reinterpret_cast<HANDLE>(1));
        SetPropW(app.host, L"StartupTray.Toolbox", reinterpret_cast<HANDLE>(1));
        SetPropW(app.host, L"StartupTray.Settings", reinterpret_cast<HANDLE>(1));
        if (args.size() == 1 && app.firstUse && !app.preferences.storage.configured &&
            !app.preferences.failed)
            detail = true;
        app.loadAlerts();
        if (app.reminders)
            app.watcher.start();
        if (!app.addTray())
            app.show(true);
        else if (args.size() < 2 || args[1] != L"--tray")
            app.show(detail);
        else
            app.observe(scan());
    }
    MSG msg{};
    for (;;) {
        DWORD count = app.watcher.count;
        DWORD event = MsgWaitForMultipleObjectsEx(count, app.watcher.events.data(), INFINITE, QS_ALLINPUT,
                                                  MWMO_INPUTAVAILABLE);
        if (event == WAIT_FAILED) {
            app.watcher.stop();
            if (!count)
                break;
            continue;
        }
        if (event < count) {
            app.watcher.signal(event);
            SetTimer(app.host, Client::noticeDelay, 1000, nullptr);
        }
        bool quit = false;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                quit = true;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (quit)
            break;
    }
    app.watcher.stop();
    destroyUI();
    if (lock)
        CloseHandle(lock);
    return 0;
}
} // namespace st

#ifndef STARTUPTRAY_TEST
int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int) {
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
    int argc = 0;
    auto argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    vector<Str> args;
    for (int i = 0; i < argc; i++)
        args.emplace_back(argv[i]);
    if (argv)
        LocalFree(argv);
    int result = st::run(inst, args);
    if (SUCCEEDED(st::apartment))
        OleUninitialize();
    return result;
}
#else
#include "tests.hpp"
#endif
