#pragma once
#include "view.hpp"
#include "watch.hpp"
#include "category_ui.hpp"
#include "transfer.hpp"
#include "installer.hpp"

namespace st {
constexpr UINT trayMessage = WM_APP + 11, showMessage = WM_APP + 12;
constexpr UINT_PTR resetNotice = 41, restoreTray = 42;
constexpr wchar_t className[] = L"StartupTray.View.2026.1";
constexpr wchar_t hostName[] = L"StartupTray.Host.2026.1";
inline UINT effectiveDpi(HMONITOR mon) {
    UINT x = 96, y = 96;
    if (FAILED(GetDpiForMonitor(mon, MDT_EFFECTIVE_DPI, &x, &y)))
        return GetDpiForSystem();
    return x;
}
bool ensurePanels(bool detailed = true);
void needApartment();
struct Client : Screen {
    HWND host = nullptr;
    HINSTANCE inst = nullptr;
    HICON trayIcon = nullptr;
    NOTIFYICONDATAW tray{};
    UINT restarted = 0;
    bool v4 = false;
    bool showing = false;
    int tries = 0;
    ULONGLONG lostAt = 0, lastClick = 0;
    Str errorDetail;
    StartupWatcher watcher;
    static constexpr UINT_PTR delayTimer = 711, usageTimer = 712;
    ULONGLONG signedIn = 0;
    void sampleLogin() {
        if (busy) {
            SetTimer(host, usageTimer, 2000, nullptr);
            return;
        }
        KillTimer(host, usageTimer);
        if (!signedIn || model.demo)
            return;
        needApartment();
        auto db = scan();
        IdentityCache id;
        id.populate(db);
        audit.sample(db, false, signedIn);
        if (workspace() && tab == HealthTab && usageOrder && !dragging())
            updateRows();
        signedIn = 0;
        invalidate();
    }
    bool fade = false;
    bool delayWarning = false, activityWarning = false;
    void observe(const Inventory& inventory) {
        if (!timeline.active)
            return;
        bool changed = timeline.observe(inventory, model.journal.records, reminders ? &unread : nullptr);
        if (section == recent && unread.empty())
            section = home;
        if (!changed || !reminders || !registered || model.demo)
            return;
        if (timeline.recentOn || timeline.recentNew) {
            auto msg = tray;
            msg.uFlags = NIF_INFO;
            msg.dwInfoFlags = NIIF_INFO | NIIF_NOSOUND;
            activityWarning = timeline.recentOn > 0;
            delayWarning = false;
            wcscpy_s(msg.szInfoTitle, activityWarning ? tr(L"检测到自启动重新开启", L"Startup enabled again")
                                                      : tr(L"发现新增启动项", L"New startup apps"));
            Str body = to_wstring(timeline.recentOn) + tr(L" 项重新开启，", L" re-enabled, ") +
                       to_wstring(timeline.recentNew) + tr(L" 项新增。点击核对。", L" new. Click to review.");
            wcsncpy_s(msg.szInfo, body.c_str(), _TRUNCATE);
            Shell_NotifyIconW(NIM_MODIFY, &msg);
        }
    }
    bool motionAllowed();
    void animate(int group, const Str& id = {});
    void finishMotion();
    void schedule();
    void wakeDelays();
    void initDesk(bool login);
    bool confirmAction(Str title, Str body);
    void delayMenu(int i);
    void deskAction(Target t);
    SavedNames alertPreference;
    PortableConfig config() const {
        return {preferences.value, simple, reminders, model.pins.ids, model.assignments.ids};
    }
    bool applyConfig(const PortableConfig& next);
    void transferConfig(Action action);
    UpdateCheck updateCheck;
    Version offered;
    std::shared_ptr<Installer> verified;
    void finishDownload(bool done);
    void checkVersion();
    void openRelease();
    void checkFinished();
    bool loadAlerts(Str file = {}) {
        alertPreference = {};
        if (file.empty())
            alertPreference.start(L"alerts.dat");
        else
            alertPreference.path = file;
        alertError = !alertPreference.load() ||
                     (!alertPreference.ids.empty() && alertPreference.ids != vector<Str>{L"0|off"});
        reminders = !alertError && alertPreference.ids.empty();
        return !alertError;
    }
    void localize() {
        useEnglish = preferences.value.english();
        useTraditional = preferences.value.traditional();
        SetWindowTextW(quick, tr(L"开机自启动", L"StartupTray"));
        SetWindowTextW(details, preview() ? tr(L"StartupTray RC 2   ·   演示模式（仅示例）",
                                               L"StartupTray RC 2   ·   Demo (sample data)")
                                          : tr(L"StartupTray RC 2   ·   详细管理",
                                               L"StartupTray RC 2   ·   Startup apps"));
        SendMessageW(edit, EM_SETCUEBANNER, TRUE,
                     LPARAM(tr(L"应用、拼音首字母或路径", L"Apps, initials or paths")));
        resetEditFont();
        wcscpy_s(tray.szTip, tr(L"StartupTray · 开机自启动", L"StartupTray · Startup apps"));
        if (registered && !model.demo) {
            auto update = tray;
            update.uFlags = NIF_TIP | NIF_SHOWTIP;
            Shell_NotifyIconW(NIM_MODIFY, &update);
        }
        errorDetail.clear();
    }
    void changePreference(Target t) {
        auto next = preferences.value;
        if (t.i < 0 || t.i > (t.act == SetLanguage ? 3 : 2))
            return;
        if (t.act == ChooseAccent)
            next.accent = t.i;
        else if (t.act == ChooseDensity)
            next.compact = bool(t.i);
        else if (t.act == ChooseGlass)
            next.glass = bool(t.i);
        else if (t.act == SetLanguage)
            next.language = t.i;
        else if (t.act == SetTheme)
            next.appearance = t.i;
        else if (t.act == SetStartPanel && t.i < 2)
            next.openManager = t.i == 1;
        else
            return;
        if (preview())
            preferences.value = next;
        else if (!preferences.save(next)) {
            notify(tr(L"设置未保存，已保留原设置。请检查文件权限。",
                      L"Could not save settings. Check folder permissions."),
                   true);
            return;
        }
        if (t.act == SetLanguage)
            localize();
        applyTheme(night());
        updateRows();
        focus = t;
        if (!preview() && preferences.backupFailed)
            notify(tr(L"设置已保存，但备用副本写入失败。", L"Settings saved. Backup failed."), true);
        else
            notify(preview() ? tr(L"演示模式，退出后重置", L"Demo settings reset on exit")
                             : tr(L"设置已保存", L"Settings saved"));
    }
    static constexpr UINT_PTR noticeDelay = 47;
    void checkForNew() {
        if (!reminders)
            return;
        if (busy || dragging() || drag >= 0 || pressed.act != None || showing ||
            (details && GetCapture() == details) || (quick && GetCapture() == quick)) {
            SetTimer(host, noticeDelay, 800, nullptr);
            return;
        }
        // A healthy timeline owns the unread list. Do not re-add an entry the
        // user already reviewed while a debounced registry event was pending.
        if (timeline.active && !model.demo && !timeline.archive.failed) {
            if (IsWindowVisible(current())) {
                read();
                if (!full)
                    placeQuick();
            } else
                observe(scan());
            return;
        }
        auto before = unread;
        int added = watcher.process(unread);
        if (before == unread)
            return;
        if (added && registered) {
            activityWarning = false;
            delayWarning = false;
            auto msg = tray;
            msg.uFlags = NIF_INFO;
            msg.dwInfoFlags = NIIF_INFO | NIIF_NOSOUND;
            wcscpy_s(msg.szInfoTitle, tr(L"检测到新的开机启动项", L"New startup apps found"));
            Str body = tr(L"新增 ", L"New startup items · ") + to_wstring(added) +
                       tr(L" 项，点击查看并决定是否允许自启动。", L". Click to review them.");
            wcsncpy_s(msg.szInfo, body.c_str(), _TRUNCATE);
            Shell_NotifyIconW(NIM_MODIFY, &msg);
        }
        if (unread.empty() && section == recent)
            section = home;
        if (IsWindowVisible(current())) {
            read();
            if (!full)
                placeQuick();
            if (added)
                notify(
                    tr(L"发现新增启动项，打开详细管理查看", L"Open the manager to review new startup apps"));
        }
    }
    void toggleReminder() {
        if (alertError) {
            act({Problem});
            return;
        }
        vector<Str> value;
        if (reminders)
            value.push_back(L"0|off");
        if (!preview() && !alertPreference.unchanged()) {
            alertError = true;
            notify(tr(L"提醒文件已变化，按 F5 重新读取。", L"Alert settings changed. Press F5 to reload."),
                   true);
            return;
        }
        if (!preview() && !alertPreference.save(value)) {
            MessageBoxW(current(),
                        tr(L"无法保存提醒设置，已保留原设置。",
                           L"Could not save the alert preference. The original setting is unchanged."),
                        appName, MB_OK | MB_ICONWARNING);
            return;
        }
        reminders = !reminders;
        if (reminders) {
            if (!model.demo)
                watcher.start();
        } else {
            watcher.stop();
            KillTimer(host, noticeDelay);
            unread.clear();
            if (section == recent)
                section = home;
            updateRows();
        }
        invalidate();
        if (IsWindowVisible(current()) || showingSettings())
            notify(reminders ? tr(L"已开启启动项变动提醒", L"Startup alerts on")
                             : tr(L"已关闭启动项变动提醒", L"Startup alerts off"));
    }
    void notify(Str s, bool problem = false) {
        note = s;
        fail = problem;
        errorDetail = problem ? s : L"";
        if (host) {
            KillTimer(host, resetNotice);
            if (!s.empty())
                SetTimer(host, resetNotice, problem ? 8500 : 3500, nullptr);
        }
        invalidate();
    }
    // Show names and live approval states before reading executable resources on first open.
    // Finishing the pass never reorders the scanned entries or changes a pressed target.
    static constexpr UINT pinDetailsMessage = WM_APP + 13;
    // Cold and uncached quick panel details run off the UI thread. Only copied pins cross the thread
    // boundary. The UI owns the live inventory; the worker never touches controls or startup settings.
    static constexpr UINT_PTR pinPoll = 714;
    struct PinRead {
        struct Job {
            HWND owner = nullptr;
            Inventory pins;
            IdentityCache metadata;
            bool ok = false;
        };
        using State = std::shared_ptr<Job>;
        State state;
        HANDLE thread = nullptr;
        // A shell extension can take longer than our deadline. Never terminate it, and
        // cap abandoned workers so repeated refreshes cannot create unbounded threads.
        std::array<HANDLE, 2> retired{};
        bool slotAvailable() {
            for (auto& h : retired)
                if (h && WaitForSingleObject(h, 0) == WAIT_OBJECT_0) {
                    CloseHandle(h);
                    h = nullptr;
                }
            return !retired[0] || !retired[1];
        }
        ULONGLONG started = 0;
        PinRead() = default;
        PinRead(const PinRead&) = delete;
        static DWORD WINAPI run(void* arg) {
            std::unique_ptr<State> keep(static_cast<State*>(arg));
            auto& job = **keep;
            if (SUCCEEDED(OleInitialize(nullptr))) {
                try {
                    job.metadata.populate(job.pins, nullptr, true);
                    job.ok = true;
                } catch (...) {
                    job.ok = false;
                }
                OleUninitialize();
            }
            PostMessageW(job.owner, pinDetailsMessage, 0, 0);
            return 0;
        }
        void start(HWND host, const Model& model) {
            discard();
            if (!host || model.pins.ids.empty() || !slotAvailable())
                return;
            state = std::make_shared<Job>();
            state->owner = host;
            for (const auto& e : model.db.entries)
                if (model.pins.has(e))
                    state->pins.entries.push_back(e);
            if (state->pins.entries.empty())
                return;
            state->metadata = model.identityCache;
            auto transfer = new State(state);
            started = GetTickCount64();
            thread = CreateThread(nullptr, 0, run, transfer, 0, nullptr);
            if (!thread)
                delete transfer;
        }
        void discard() {
            if (thread && WaitForSingleObject(thread, 0) == WAIT_TIMEOUT && slotAvailable())
                retired[retired[0] ? 1 : 0] = thread;
            else if (thread)
                CloseHandle(thread);
            thread = nullptr;
            state.reset();
        }
        // The worker retains its own snapshot when a refresh supersedes it or the user exits.
        bool finish(Model* model, bool* loaded = nullptr) {
            const DWORD result = thread ? WaitForSingleObject(thread, 0) : WAIT_FAILED;
            if (result == WAIT_TIMEOUT)
                return false;
            const bool ok = result == WAIT_OBJECT_0 && state && state->ok;
            if (loaded)
                *loaded = ok;
            if (model && ok) {
                for (auto& item : model->db.entries) {
                    if (auto src = state->pins.find(item.id()); src && src->sameSource(item))
                        item.identity = src->identity;
                }
                model->identityCache = std::move(state->metadata);
            }
            discard();
            return true;
        }
        ~PinRead() {
            discard();
            for (auto h : retired)
                if (h)
                    CloseHandle(h);
        }
    } pinRead;
    bool initialQuick = true;
    bool finishPinDetails() {
        if (!cache.defer)
            return true;
        bool loaded = false;
        if (!pinRead.finish(!full && !model.demo ? &model : nullptr, &loaded)) {
            if (GetTickCount64() - pinRead.started < 6000 && host && SetTimer(host, pinPoll, 30, nullptr))
                return false;
            pinRead.discard();
            notify(tr(L"应用信息读取超时，按 F5 重试", L"App details timed out. Press F5 to retry."), true);
        } else if (!loaded)
            notify(tr(L"应用信息暂不可用，按 F5 重试", L"App details unavailable. Press F5 to retry."), true);
        if (host)
            KillTimer(host, pinPoll);
        cache.unavailable = !loaded;
        cache.defer = false;
        invalidate();
        return true;
    }
    void read(bool clear = false, bool light = false) {
        if (clear)
            offset = 0;
        if (pinRead.state)
            pinRead.discard();
        if (host)
            KillTimer(host, pinPoll);
        ++cache.scan;
        const bool quickScan = !full && !model.demo;
        model.reload(!full, quickScan);
        cache.defer = cache.unavailable = false;
        if (quickScan) {
            const std::set<Str> wanted(model.pins.ids.begin(), model.pins.ids.end());
            const bool hasPins = std::any_of(model.db.entries.begin(), model.db.entries.end(),
                                             [&](const Entry& e) { return wanted.count(e.id()) != 0; });
            if (hasPins && (light || !model.identityCache.populate(model.db, &wanted, true, true))) {
                cache.defer = true;
                pinRead.start(host, model);
                if (pinRead.thread) {
                    if (!SetTimer(host, pinPoll, 300, nullptr)) {
                        pinRead.discard();
                        finishPinDetails();
                    }
                } else
                    finishPinDetails();
            }
        }
        observe(model.db);
        updateRows();
    }
    bool addTray() {
        tray = {};
        tray.cbSize = sizeof(tray);
        tray.hWnd = host;
        tray.uID = 1;
        tray.uFlags = NIF_MESSAGE | NIF_TIP | NIF_ICON | NIF_SHOWTIP;
        tray.uCallbackMessage = trayMessage;
        tray.hIcon = trayIcon;
        wcscpy_s(tray.szTip, tr(L"StartupTray · 开机自启动", L"StartupTray · Startup apps"));
        registered = Shell_NotifyIconW(NIM_ADD, &tray) != 0;
        if (registered) {
            tray.uVersion = NOTIFYICON_VERSION_4;
            v4 = Shell_NotifyIconW(NIM_SETVERSION, &tray) != 0;
            tries = 0;
            KillTimer(host, restoreTray);
        } else if (tries++ < 8)
            SetTimer(host, restoreTray, 3000, nullptr);
        else
            KillTimer(host, restoreTray);
        return registered;
    }
    void endTour(bool remember) {
        tourStep = -1;
        bool failed = false;
        if (remember && firstUse) {
            if (!model.demo && (!welcome.unchanged() || !welcome.save({L"g|done"})))
                failed = true;
            firstUse = false;
        }
        hover = focus = pressed = {};
        if (full)
            layout(clientW, height);
        if (failed)
            notify(tr(L"未能保存引导进度，下次启动可能再次显示",
                      L"Tour preference could not be saved. It may appear next time."),
                   true);
        invalidate();
    }
    void setTourStep(int next) {
        if (next >= tourCount) {
            endTour(true);
            return;
        }
        tourStep = std::max(0, next);
        resetDrag();
        hover = focus = {};
        offset = wheelDelta = 0;
        layout(clientW, height);
        invalidate();
    }
    void replayTour() {
        if (!full)
            show(true, false);
        if (!full || !details)
            return;
        if (dragging() || drag >= 0)
            cancelMove();
        if (GetFocus() == edit)
            SetFocus(details);
        act({OpenGroup, home});
        setTourStep(0);
    }
    void tourKey(UINT vk, bool shift) {
        if (vk == VK_ESCAPE) {
            endTour(true);
            return;
        }
        if (vk == VK_F1) {
            setTourStep(0);
            return;
        }
        if (vk == VK_LEFT || vk == VK_BACK) {
            setTourStep(tourStep - 1);
            return;
        }
        if (vk == VK_RIGHT) {
            setTourStep(tourStep + 1);
            return;
        }
        if (vk == VK_TAB) {
            const Action order[] = {TourNext, TourSkip, TourBack};
            const int n = tourStep ? 3 : 2;
            int i = 0;
            while (i < n && order[i] != focus.act)
                ++i;
            focus = {order[i == n ? (shift ? n - 1 : 0) : (i + (shift ? n - 1 : 1)) % n]};
            invalidate();
        }
        if (vk == VK_RETURN || vk == VK_SPACE)
            act(focus.act == TourSkip || focus.act == TourBack ? focus : Target{TourNext});
    }
    void expirePanelCache() {
        // A queued timer can arrive after reopening the window.
        if (IsWindowVisible(current()))
            return;
        snapshot.clear();
        cache.images.clear();
        model.identityCache.files.clear();
        model.identityCache.links.clear();
        if (cache.defer) {
            pinRead.discard();
            cache.defer = false;
            KillTimer(host, pinPoll);
        }
    }
    void hide() {
        if (touring())
            endTour(false);
        if (motionAt)
            finishMotion();
        cancelMove();
        if (!registered) {
            PostQuitMessage(0);
            return;
        }
        ShowWindow(current(), SW_HIDE);
        profiles.plan.clear();
        cache.trim(8);
        if (!SetTimer(host, expireQuick, 20000, nullptr))
            expirePanelCache();
        hover = {};
        focus = {};
        pressed = {};
        if (drag >= 0) {
            ReleaseCapture();
            drag = -1;
        }
    }
    void placeQuick() {
        RECT anchor{};
        NOTIFYICONIDENTIFIER id{};
        id.cbSize = sizeof(id);
        id.hWnd = host;
        id.uID = 1;
        POINT pt{};
        GetCursorPos(&pt);
        const bool valid =
            registered && SUCCEEDED(Shell_NotifyIconGetRect(&id, &anchor)) && anchor.right > anchor.left;
        if (valid)
            pt = {(anchor.left + anchor.right) / 2, (anchor.top + anchor.bottom) / 2};
        auto mon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi = {sizeof(mi)};
        GetMonitorInfoW(mon, &mi);
        const auto& a = mi.rcWork;
        dpi = effectiveDpi(mon);
        const int pad = px(10);
        int w = std::min<int>(px(382), a.right - a.left - 2 * pad);
        int h = std::min<int>(px(quickHeight()), a.bottom - a.top - 2 * pad);
        int x = valid ? pt.x - w / 2 : a.right - w - pad, y = a.bottom - h - pad;
        if (valid && pt.y <= a.top + pad)
            y = a.top + pad;
        else if (valid && (pt.x < a.left || pt.x >= a.right))
            y = pt.y - h / 2;
        x = std::clamp<int>(x, a.left + pad, a.right - w - pad);
        y = std::clamp<int>(y, a.top + pad, a.bottom - h - pad);
        SetWindowPos(quick, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE);
        RECT c;
        GetClientRect(quick, &c);
        layout(dip(c.right), dip(c.bottom));
    }
    void show(bool detailed, bool allowTour = true) {
        if (busy || showing)
            return;
        if (motionAt)
            finishMotion();
        // On the first tray click, overlap metadata I/O with creation of the drawing surface.
        const bool cold = !quick && !detailed && !full && initialQuick && !model.demo;
        if (cold)
            read(true, true);
        // Reuse the snapshot for the initial read only. All interactive actions
        // and worker threads consult Windows directly.
        startupPaths = {};
        if (!ensurePanels(detailed)) {
            MessageBoxW(host,
                        tr(L"无法打开面板，请退出并重新启动。",
                           L"Could not open the panel. Please exit and restart."),
                        appName, MB_ICONERROR);
            PostQuitMessage(1);
            return;
        }
        if (touring())
            endTour(false);
        showing = true;
        if (full != detailed) {
            ShowWindow(current(), SW_HIDE);
            cache.trim(8);
        }
        KillTimer(host, expireQuick);
        if (detailed)
            snapshot.clear();
        full = detailed;
        if (full) {
            section = home;
            pendingGroup = -1;
            model.filter = Model::All;
            if (!query.empty())
                SetWindowTextW(edit, L"");
        }
        HWND wnd = current();
        if (!cold)
            read(true, initialQuick && !full);
        if (!full)
            initialQuick = false;
        applyTheme(night());
        if (full) {
            dpi = GetDpiForWindow(wnd);
            resetEditFont();
            RECT rc;
            GetClientRect(wnd, &rc);
            if (allowTour && firstUse)
                tourStep = 0;
            layout(dip(rc.right), dip(rc.bottom));
        } else
            placeQuick();
#ifndef STARTUPTRAY_TEST
        if (!full && !IsWindowVisible(wnd) && motionAllowed()) {
            SetWindowLongPtrW(wnd, GWL_EXSTYLE, GetWindowLongPtrW(wnd, GWL_EXSTYLE) | WS_EX_LAYERED);
            fade = true;
            motionAt = GetTickCount64();
            SetLayeredWindowAttributes(wnd, 0, 124, LWA_ALPHA);
            if (!SetTimer(host, motionId, 16, nullptr))
                finishMotion();
        }
        ShowWindow(wnd, IsIconic(wnd) ? SW_RESTORE : SW_SHOW);
        SetForegroundWindow(wnd);
        SetFocus(wnd);
#endif
        invalidate();
        UpdateWindow(wnd);
        showing = false;
    }
    void goSettings() {
        ShellExecuteW(current(), L"open", L"ms-settings:startupapps", nullptr, nullptr, SW_SHOWNORMAL);
    }
    void aboutEntry(const Entry& e) {
        const auto& target = cache.get(e, model.demo).target;
        const Str& vendor = e.identity.vendor;
        Str info = clean(e.name).substr(0, 256) + tr(L"\n\n分类　", L"\n\nCategory    ") +
                   model.labelFor(model.group(e)) + tr(L"\n来源　", L"\nSource    ") + label(e.src) + L"\n";
        audit.group(model.db);
        info += tr(L"建议　", L"Advice  ") + audit.advice(e, model.demo) + L"\n";
        info += tr(L"数字签名　", L"Embedded signature  ") + signatureLabel(e, model.demo) + L"\n";
        if (audit.copies(e) > 1)
            info += tr(L"相同目标　", L"Same target  ") + to_wstring(audit.copies(e)) +
                    tr(L" 个启动入口，参数可能不同\n", L" entries. Arguments may differ.\n");
        info += tr(L"资源样本　", L"Resource sample  ") + audit.impact(e) + L"\n";
        info += tr(L"用途参考　", L"Typical purpose    ") + purpose(e) + L"\n";
        info += tr(L"文件核对　", L"File check    ") + healthLabel(healthOf(e, model.demo)) + L"\n";
        if (delays.get(e.id()))
            info += tr(L"延迟计划　请到工具箱核对\n", L"Delay configured. Review it in Toolbox.\n");
        auto automatic = classify(e);
        if (model.manual(e) >= 0)
            info += tr(L"分类依据　手动指定（自动分类为「", L"Assigned manually (automatic match “") +
                    model.labelFor(automatic.group) + tr(L"」）\n", L"”)\n");
        else
            info += tr(L"分类依据　", L"Matched by    ") + automatic.reason + L"\n";
        if (!e.identity.product.empty())
            info += tr(L"产品　", L"Product    ") + e.identity.product.substr(0, 96) + L"\n";
        if (!e.identity.description.empty())
            info += tr(L"说明　", L"Description    ") + e.identity.description.substr(0, 128) + L"\n";
        if (!vendor.empty())
            info += tr(L"公司　", L"Company    ") + vendor.substr(0, 128) +
                    tr(L"（文件信息）\n", L" (file metadata)\n");
        info += tr(L"状态　", L"Status    ") + Str(!e.state.known()    ? tr(L"未知", L"Unknown")
                                                   : e.state.enabled() ? tr(L"已开启", L"Enabled")
                                                                       : tr(L"已关闭", L"Disabled"));
        if (!target.empty())
            info += tr(L"\n\n应用路径\n", L"\n\nApp path\n") + clean(target).substr(0, 540);
        if (folder(e.src) && e.cmd != target)
            info += tr(L"\n\n启动文件\n", L"\n\nStartup file\n") + clean(e.cmd).substr(0, 540);
        if (!folder(e.src))
            info += tr(L"\n\n注册表位置\n", L"\n\nRegistry location\n") +
                    Str(all(e.src) ? L"HKLM\\" : L"HKCU\\") + runKey +
                    (e.src == Machine32 ? tr(L" (32 位视图)", L" (32-bit view)") : L"");
        if (!e.writable())
            info += tr(L"\n\n此项仅供查看，请前往 Windows 启动设置核对。",
                       L"\n\nRead-only item. Check Windows startup settings.");
        else if (all(e.src))
            info += tr(L"\n\n更改对全部用户生效，需要管理员确认。",
                       L"\n\nChanges affect all users and require administrator approval.");
        MessageBoxW(current(), info.c_str(), tr(L"应用详情", L"App details"), MB_ICONINFORMATION | MB_OK);
    }
    void cancelMove() {
        resetDrag();
        if ((details && GetCapture() == details) || (quick && GetCapture() == quick))
            ReleaseCapture();
        invalidate();
    }
    void trackMove(int x, int y) {
        if (motionGroup >= 0) {
            cancelMove();
            return;
        }
        if (!dragging()) {
            moving = pressed;
            pressed = {};
            hover = {};
            SetTimer(details, dragTimer, 80, nullptr);
        }
        pointerX = x;
        pointerY = y;
        SetCursor(LoadCursorW(nullptr, locateDrop(x, y).valid() ? IDC_SIZEALL : IDC_NO));
        invalidate();
    }
    void autoScroll() {
        if (!dragging() || pointerX < 0 || pointerX > width)
            return;
        int y = scrollStart(), end = overview() ? groupBottom() : height - bottom();
        int step = overview() ? 18 : 1;
        if (pointerY >= y - 6 && pointerY < y + 20)
            roll(offset - step);
        else if (pointerY < height && pointerY >= end - 20)
            roll(offset + step);
    }
    void finishMove(int x, int y) {
        auto to = locateDrop(x, y);
        const int item = moving.i;
        cancelMove();
        if (!to.valid() || item < 0 || item >= int(model.db.entries.size()))
            return;
        const auto& entry = model.db.entries[item];
        Str name = friendlyName(entry);
        bool added = to.lane < 0 && !model.pins.has(entry);
        bool regroup = to.lane >= 0 && to.lane != model.group(entry);
        auto ec = to.lane < 0 ? model.placePin(item, to.position) : model.arrange(item, to.lane, to.position);
        if (ec) {
            notify(
                tr(L"无法保存排列，原顺序已保留", L"Could not save the order. The previous order was kept."),
                true);
            return;
        }
        updateRows();
        if (regroup)
            notify(name + tr(L" 已移至「", L" moved to “") + model.labelFor(to.lane) + tr(L"」", L"”"));
        else if (added)
            notify(name + tr(L" 已置顶，并加入快捷面板", L" pinned to the quick panel"));
        else
            notify(to.lane < 0 ? tr(L"已调整常用顺序", L"Pin order saved")
                               : tr(L"已调整分类内顺序", L"Category order saved"));
    }
    void nameDialog(int k = -1, const Entry* move = nullptr) {
        if (!full || busy)
            return;
        bool creating = k < 0;
        if (creating)
            k = model.availableGroup();
        if (k < 0) {
            notify(tr(L"已创建 25 个自定义分类，请先整理已有分类",
                      L"The limit is 25 custom categories. Remove one to continue."));
            return;
        }
        busy = true;
        NameDialog dialog{model, k, move, creating};
        auto result = DialogBoxParamW(inst, MAKEINTRESOURCEW(101), details, NameDialog::proc,
                                      reinterpret_cast<LPARAM>(&dialog));
        busy = false;
        if (result == -1) {
            notify(tr(L"无法打开分类编辑窗口", L"Could not open the category editor"), true);
            return;
        }
        if (result != IDOK)
            return;
        if (creating) {
            section = home;
            model.filter = Model::All;
            if (!query.empty())
                SetWindowTextW(edit, L"");
            pendingGroup = move ? -1 : k;
            opened[k] = move != nullptr;
        }
        updateRows();
        notify(creating ? (move ? tr(L"已新建分类并移入应用", L"Category created and app moved")
                                : tr(L"分类已新建，拖入应用或右键卡片选择此分类",
                                     L"Category created. Drag an app here or right-click its card."))
                        : tr(L"已更新分类名称", L"Category name updated"));
        if (creating)
            roll(groupY(k));
    }
    void manageGroup(int k, POINT pt) {
        if (!full || busy || !model.validGroup(k))
            return;
        HMENU menu = CreatePopupMenu();
        if (!menu)
            return;
        busy = true;
        AppendMenuW(menu, MF_STRING | MF_GRAYED, 0, menuLabel(model.labelFor(k)).c_str());
        AppendMenuW(menu, MF_STRING, 1, tr(L"重命名…", L"Rename…"));
        if (k >= BuiltinCount)
            AppendMenuW(menu, MF_STRING, 2, tr(L"删除分类…", L"Delete category…"));
        else if (model.labelFor(k) != groupLabel(k))
            AppendMenuW(menu, MF_STRING, 3, tr(L"恢复默认名称", L"Restore original name"));
        int command = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, pt.x, pt.y, 0,
                                     details, nullptr);
        DestroyMenu(menu);
        if (command == 2) {
            Str question = tr(L"删除分类「", L"Delete “") + model.labelFor(k) +
                           tr(L"」？\n\n其中的应用将恢复自动分类。置顶和开机启动状态会保留。",
                              L"”?\n\nApps will be classified automatically. Their pins and startup settings "
                              L"will be kept.");
            if (MessageBoxW(details, question.c_str(), tr(L"删除分类", L"Delete category"),
                            MB_OKCANCEL | MB_ICONQUESTION | MB_DEFBUTTON2) != IDOK)
                command = 0;
        }
        busy = false;
        if (command == 1)
            nameDialog(k);
        else if (command == 2 || command == 3) {
            DWORD err = command == 2 ? model.deleteGroup(k) : model.nameGroup(k, groupLabel(k));
            if (err)
                notify(tr(L"分类修改未保存", L"Category change not saved"), true);
            else {
                updateRows();
                notify(command == 2 ? tr(L"已删除分类，应用已恢复自动分类",
                                         L"Category deleted. Automatic grouping restored.")
                                    : tr(L"已恢复默认名称", L"Original name restored"));
            }
        }
    }
    bool fileAvailable(const Entry& e) const {
        return !model.demo && healthOf(e, false) == Health::Present && extension(appPath(e)) == L".exe";
    }
    bool fileAction(const Entry& e, bool properties) {
        if (!fileAvailable(e))
            return false;
        Str path = appPath(e);
        if (properties) {
            SHELLEXECUTEINFOW info{sizeof(info)};
            info.hwnd = details;
            info.fMask = SEE_MASK_INVOKEIDLIST | SEE_MASK_FLAG_NO_UI;
            info.lpVerb = L"properties";
            info.lpFile = path.c_str();
            info.nShow = SW_SHOWNORMAL;
            return ShellExecuteExW(&info);
        }
        PIDLIST_ABSOLUTE pidl = nullptr;
        if (FAILED(SHParseDisplayName(path.c_str(), nullptr, &pidl, 0, nullptr)))
            return false;
        HRESULT result = SHOpenFolderAndSelectItems(pidl, 0, nullptr, 0);
        CoTaskMemFree(pidl);
        return SUCCEEDED(result);
    }
    void editGroup(int index, POINT point) {
        if (!full || busy || index < 0 || index >= int(model.db.entries.size()))
            return;
        Entry entry = model.db.entries[index];
        auto currentGroup = model.group(entry);
        HMENU pick = CreatePopupMenu();
        if (!pick)
            return;
        busy = true;
        AppendMenuW(pick, MF_STRING, 202, tr(L"建议与应用详情", L"Advice and app details"));
        AppendMenuW(pick, MF_STRING, 203,
                    model.pins.has(entry) ? tr(L"取消置顶", L"Unpin")
                                          : tr(L"置顶到快捷面板", L"Pin to quick panel"));
        UINT flags = MF_STRING | (fileAvailable(entry) ? 0 : MF_GRAYED);
        AppendMenuW(pick, flags, 204, tr(L"打开文件所在位置", L"Open file location"));
        AppendMenuW(pick, flags, 205, tr(L"文件属性", L"File properties"));
        AppendMenuW(pick, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(pick, MF_STRING | MF_GRAYED, 0, tr(L"移动到分类", L"Move to category"));
        appendGroupMenu(pick, model, 100, currentGroup);
        AppendMenuW(pick, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(pick, MF_STRING, 201, tr(L"新建分类并移入…", L"New category and move…"));
        Str def = tr(L"恢复默认（", L"Use automatic group (") + model.labelFor(classify(entry).group) +
                  tr(L"）", L")");
        AppendMenuW(pick, MF_STRING | (model.manual(entry) < 0 ? MF_GRAYED : 0), 200, menuLabel(def).c_str());
        int cmd = TrackPopupMenu(pick, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, point.x, point.y, 0,
                                 details, nullptr);
        DestroyMenu(pick);
        if (cmd == 202 || cmd == 203) {
            busy = false;
            if (index < int(model.db.entries.size()) && entry.sameSource(model.db.entries[index]))
                act({cmd == 202 ? Info : PinIt, index});
            return;
        }
        if (cmd == 204 || cmd == 205) {
            if (!fileAction(entry, cmd == 205))
                notify(tr(L"无法访问目标文件，请刷新后重试", L"File unavailable. Refresh and try again."),
                       true);
            busy = false;
            return;
        }
        if (cmd == 201) {
            busy = false;
            nameDialog(-1, &entry);
            return;
        }
        if (cmd == 200 || (cmd >= 100 && cmd < 100 + CategoryCount && model.manual(entry) != cmd - 100)) {
            int next = cmd == 200 ? -1 : cmd - 100;
            if (model.assign(entry, next))
                notify(tr(L"分类保存失败，请查看读取状态", L"Could not save category. Check scan status."),
                       true);
            else {
                updateRows();
                notify(friendlyName(entry) + tr(L" 已移至「", L" moved to “") +
                       model.labelFor(model.group(entry)) + tr(L"」", L"”"));
            }
        }
        busy = false;
    }
    void menu(bool trayMenu) {
        if (busy)
            return;
        busy = true;
        HMENU menu = CreatePopupMenu();
        auto item = [&](UINT n, const wchar_t* name) { AppendMenuW(menu, MF_STRING, n, name); };
        if (trayMenu) {
            item(1, tr(L"快捷面板", L"Quick panel"));
            item(2, tr(L"详细管理", L"Manage apps"));
            SetMenuDefaultItem(menu, 1, FALSE);
            AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        }
        if (!trayMenu) {
            HMENU categories = CreatePopupMenu();
            if (categories) {
                appendGroupMenu(categories, model, 500);
                AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(categories),
                            tr(L"管理分类", L"Manage categories"));
            }
        }
        if (!trayMenu)
            item(16, tr(L"精简启动项 · 预览…", L"Preview a lean startup…"));
        item(18, tr(L"新手引导\tF1", L"Guided tour\tF1"));
        item(19, tr(L"通知中心", L"Notifications"));
        item(13, tr(L"自启动时间线\tCtrl+L", L"Timeline\tCtrl+L"));
        if (trayMenu)
            for (int k = 0; k < 3; k++) {
                Str name = profileName(k) + tr(L"模式  ·  预览…", L"  ·  Preview…");
                item(14 + k, name.c_str());
            }
        item(12, tr(L"启动工具箱\tCtrl+T", L"Toolbox\tCtrl+T"));
        item(11, tr(L"设置\tCtrl+,", L"Settings\tCtrl+,"));
        item(10, tr(L"操作历史与恢复\tCtrl+H", L"History and restore\tCtrl+H"));
        if (!model.demo) {
            item(3, tr(L"Windows 启动设置", L"Windows startup settings"));
            item(4, tr(L"个人启动文件夹", L"My Startup folder"));
            if (!trayMenu)
                item(5, tr(L"将 StartupTray 添加到启动项…", L"Add StartupTray to startup…"));
        }
        AppendMenuW(menu, MF_STRING | (reminders ? MF_CHECKED : 0), 8,
                    tr(L"启动项变动提醒", L"Startup alerts"));
        if (!unread.empty())
            item(9, tr(L"查看新增启动项", L"Review new apps"));
        if (!trayMenu)
            item(17, simple ? tr(L"切换到专业视图", L"Switch to Pro view")
                            : tr(L"切换到简洁视图", L"Switch to Simple view"));
        item(6, tr(L"关于与读取状态", L"About and scan status"));
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        item(7, tr(L"退出 StartupTray", L"Exit StartupTray"));
        HWND owner = trayMenu ? host : current();
        POINT pt;
        GetCursorPos(&pt);
        SetForegroundWindow(owner);
        int sel = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY | TPM_RIGHTALIGN, pt.x,
                                 pt.y, 0, owner, nullptr);
        PostMessageW(owner, WM_NULL, 0, 0);
        DestroyMenu(menu);
        busy = false;
        if (sel && trayMenu && touring())
            endTour(false);
        if (sel == 18)
            replayTour();
        else if (sel >= 500 && sel < 500 + CategoryCount)
            manageGroup(sel - 500, pt);
        else if (sel == 1 || sel == 2)
            show(sel == 2);
        else if (sel == 17)
            act({ChooseView, simple ? 0 : 1});
        else if (sel == 19)
            act({Desk, AlertsTab});
        else if (sel == 13)
            act({Desk, LogTab});
        else if (sel >= 14 && sel <= 16) {
            act({Desk, ProfilesTab});
            act({ProfileMode, sel - 14});
        } else if (sel == 12) {
            if (trayMenu)
                show(true, false);
            act({Desk});
        } else if (sel == 10 || sel == 11) {
            if (trayMenu)
                show(true, false);
            act({sel == 10 ? HistoryPage : SettingsPage});
        } else if (sel == 3)
            goSettings();
        else if (sel == 4) {
            auto dir = known(FOLDERID_Startup);
            if (!dir.empty())
                ShellExecuteW(owner, L"open", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        } else if (sel == 5)
            act({Choose}, exePath());
        else if (sel == 8)
            toggleReminder();
        else if (sel == 9) {
            show(true, false);
            act({ReviewNew});
        } else if (sel == 6) {
            if (trayMenu)
                show(true, false);
            act({Problem});
        } else if (sel == 7)
            PostQuitMessage(0);
        else if (trayMenu && IsWindowVisible(current()))
            SetForegroundWindow(current());
    }
    void errors() {
        if (model.demo) {
            MessageBoxW(
                current(),
                tr(L"演示模式使用示例数据。修改仅在本窗口生效，退出演示即清空。不会扫描或修改实际启动项。",
                   L"This demo uses samples. Changes are held in memory until the window closes. Real "
                   L"startup items are never scanned or modified."),
                L"StartupTray   0.9.13 RC 2", MB_ICONINFORMATION | MB_OK);
            return;
        }
        Str msg = tr(L"StartupTray   0.9.13 RC 2\n\n本次检测到 ",
                     L"StartupTray   0.9.13 RC 2\n\nStartup items found  ") +
                  to_wstring(model.db.entries.size()) + tr(L" 项。\n", L".\n");
        msg += scanSummary() + L"\n";
        if (model.db.incomplete)
            msg += tr(L"未读部分不计入总数，请勿据此判断应用已删除或已禁用。按 F5 重试。\n",
                      L"Totals exclude unread data. Missing apps may still be enabled. Press F5 to retry.\n");
        msg += tr(L"离线词库含 ", L"Offline catalog  ") + to_wstring(dictionary().programs.size()) +
               tr(L" 条软件及产品系列记录。\n右键分类可改名，右键应用可调整分类。分类不代表安全验证。\n",
                  L" app families.\nRight-click a category to rename it or an app to move it. Categories do "
                  L"not verify safety.\n");
        if (reminders)
            msg += tr(L"\n变动提醒已开启。启动来源监听 ", L"\nAlerts on. Startup sources watched  ") +
                   to_wstring(watcher.sourceCount()) + L"/5" + tr(L"，开关监听 ", L", state watches  ") +
                   to_wstring(watcher.approvalCount()) +
                   tr(L"/2。再次启动时也会比较上次记录。\n", L"/2. Changes are also checked on restart.\n");
        else
            msg += tr(L"\n启动项变动提醒已关闭。\n", L"\nStartup alerts are off.\n");
        if (model.journal.failed)
            msg += tr(L"\n备份读写失败。请检查磁盘空间和本地目录权限，按 F5 "
                      L"重试。若历史文件损坏，请退出后先将 history-v1.dat 改名留存，再启动以建立新历史。\n",
                      L"\nBackup unavailable. Check disk space and folder permissions. Press F5 to retry. If "
                      L"the file is damaged, exit, rename history-v1.dat to keep a copy and restart to begin "
                      L"a new history.\n");
        msg +=
            tr(L"\n历史文件位于 %LOCALAPPDATA%\\StartupTray\\history-v1.dat，记录最近 100 条启动项变更。\n",
               L"\nThe last 100 changes are stored in %LOCALAPPDATA%\\StartupTray\\history-v1.dat.\n");
        if (preferences.failed || alertError) {
            msg += tr(L"\n无法读取设置文件，请检查权限并按 F5 重试。若文件已损坏，请完全退出并在 "
                      L"%LOCALAPPDATA%\\StartupTray 将下列文件改名留存，再打开程序。\n",
                      L"\nCannot read preferences. Check permissions and press F5. For a damaged file, quit "
                      L"and rename it in %LOCALAPPDATA%\\StartupTray before reopening the app.\n");
            if (preferences.failed)
                msg += L"settings-v1.dat\n";
            if (alertError)
                msg += L"alerts.dat\n";
        }
        if (preferences.backupFailed)
            msg += tr(L"\n设置副本未更新，请检查本地目录权限和磁盘空间。\n",
                      L"\nSettings backup failed. Check folder permissions and disk space.\n");
        if (model.categoryError)
            msg += tr(L"\n无法读取自定义分类，暂时显示默认分类。\n",
                      L"\nCannot read custom categories. Showing defaults.\n");
        if (model.pinError)
            msg += tr(L"\n无法读取常用列表，将显示默认应用。\n", L"\nCannot read pins. Showing defaults.\n");
        if (!model.db.issues.empty()) {
            msg += tr(L"\n以下来源未能完整读取（括号中是错误码）\n",
                      L"\nIncomplete sources (error codes in parentheses)\n");
            for (const auto& problem : model.db.issues)
                msg += problem + L"\n";
        }
        if (model.db.denied)
            msg +=
                tr(L"有来源拒绝访问，列表可能不完整。请在 Windows 设置 → 应用 → 启动中核对，再按 F5 重试。\n",
                   L"Access was denied. Check Windows Settings > Apps > Startup, then press F5 to retry.\n");
        if (incidentCount)
            msg += tr(L"\n检测到未完成的写入，请在操作历史中核对待确认项。\n",
                      L"\nInterrupted writes detected. Check pending items in History.\n");
        if (timeline.archive.failed || timeline.backup.failed)
            msg += tr(L"\n时间线或快照读写失败，原始文件已保留。\n",
                      L"\nTimeline or snapshot unavailable. Original files preserved.\n");
        if (!errorDetail.empty())
            msg += L"\n" + errorDetail + L"\n";
        msg +=
            tr(L"\n管理范围包括个人与全部用户的 Run 项、32 位 Run 项和两个启动文件夹。其他来源请查看 Windows "
               L"设置。\n\nF5 刷新　Ctrl+F 搜索　Ctrl+Z 撤销\nCtrl+, 设置　Ctrl+H 历史　Ctrl+L 时间线　Esc "
               L"返回\n\n",
               L"\nCovers personal and machine Run keys, 32-bit Run entries and both Startup folders. For "
               L"other sources, check Windows Settings.\n\nF5 Refresh    Ctrl+F Search    Ctrl+Z "
               L"Undo\nCtrl+, Settings    Ctrl+H History    Ctrl+L Activity    Esc Back\n\n");
        msg += registered
                   ? tr(L"关闭窗口后驻留托盘，右键托盘图标可退出。",
                        L"Closing the window keeps StartupTray in the tray. Right-click its icon to exit.")
                   : tr(L"托盘不可用，关闭窗口将退出程序。",
                        L"Tray unavailable. Closing the window exits StartupTray.");
        MessageBoxW(current(), msg.c_str(), tr(L"关于与读取状态", L"About and scan status"),
                    MB_OK | MB_ICONINFORMATION);
    }
    void act(Target t, Str selected = {}) {
        if (busy || t.act == None || t.act == Scroll)
            return;
        if (touring()) {
            if (t.act == TourNext || t.act == TourSpot)
                setTourStep(tourStep + 1);
            else if (t.act == TourSkip)
                endTour(true);
            else if (t.act == TourBack)
                setTourStep(tourStep - 1);
            return;
        }
        if (t.act == StartTour) {
            replayTour();
            return;
        }
        if (cache.defer && (t.act == Info || t.act == PinIt || t.act == Modify || t.act == Undo) &&
            !finishPinDetails()) {
            notify(tr(L"正在读取应用信息，请稍后再点", L"Loading app details. Try again shortly."));
            return;
        }
        if (cache.unavailable && (t.act == Info || t.act == PinIt || t.act == Modify || t.act == Undo)) {
            notify(tr(L"请先按 F5 重新读取应用信息", L"Press F5 to reload app details first."), true);
            return;
        }
        if (t.act == Hide) {
            hide();
            return;
        }
        if (t.act == Manage || t.act == Back) {
            show(t.act == Manage);
            return;
        }
        if (model.demo && (t.act == Choose || t.act == Windows)) {
            notify(tr(L"演示模式仅供试用示例应用", L"Demo mode uses sample apps only"));
            return;
        }
        if (t.act == Windows) {
            goSettings();
            return;
        }
        if (t.act == Tools) {
            menu(false);
            return;
        }
        if (showingSettings() && (t.act == ChooseAccent || t.act == ChooseDensity || t.act == ChooseGlass)) {
            changePreference(t);
            return;
        }
        if (t.act == ChooseView) {
            bool next = t.i == 1;
            if (simple == next)
                return;
            if (motionAt)
                finishMotion();
            simple = next;
            offset = 0;
            updateRows();
            if (!model.demo && (modeProblem || !layoutMode.unchanged() ||
                                !layoutMode.save({simple ? L"V|simple" : L"V|pro"})))
                notify(tr(L"视图只在本次会话生效", L"View changed for this session only"));
            return;
        }
        if (t.act == ShowFiltered && overview() && t.i >= Model::All && t.i <= Model::Off) {
            act({OpenGroup, allApps});
            act({Filter, t.i});
            return;
        }
        if (t.act == ExportConfig || t.act == ImportConfig || t.act == ResetConfig) {
            if (showingSettings())
                transferConfig(t.act);
            return;
        }
        if (t.act >= SetHotkey) {
            deskAction(t);
            return;
        }
        if (t.act == SettingsPage) {
            if (!full)
                show(true, false);
            act({OpenGroup, settings});
            return;
        }
        if (showingSettings()) {
            if (t.act == SetLanguage || t.act == SetTheme || t.act == SetStartPanel) {
                changePreference(t);
                return;
            }
            if (t.act == AlertSwitch) {
                toggleReminder();
                return;
            }
            if (t.act != HistoryPage && t.act != OpenGroup && t.act != Problem && t.act != Refresh)
                return;
        }
        if (t.act == HistoryPage) {
            if (!full)
                show(true, false);
            justReady = false;
            act({OpenGroup, past});
            return;
        }
        if (t.act == FilterHistory && showingHistory()) {
            justReady = t.i == 1;
            offset = 0;
            updateRows();
            return;
        }
        if (t.act == HistoryInfo && showingHistory() && t.i >= 0 && t.i < int(model.journal.records.size())) {
            busy = true;
            const auto& r = model.journal.records[t.i];
            Str text = r.title + L"\n" + clean(r.name).substr(0, 192) + L"\n\n" + r.stamp() + L"\n" +
                       label(r.src) + L"\n" + r.description() + L"\n\n" + recoveryLabel(availability[t.i], r);
            if (r.pending)
                text += tr(L"\n上次操作结果未能确认，请先核对当前状态。",
                           L"\nThe previous operation could not be verified. Check its current state.");
            if (availability[t.i] == Recovery::Changed)
                text += tr(L"\n来源、命令、快捷方式或开关状态发生变化。为避免覆盖其他修改，已停止恢复。",
                           L"\nThe source, command, shortcut or state changed. Restore was stopped to "
                           L"preserve other changes.");
            if (availability[t.i] == Recovery::Missing)
                text += tr(L"\n此启动项已移除或当前无法读取。", L"\nThis item is missing or cannot be read.");
            MessageBoxW(current(), text.c_str(), tr(L"变更详情", L"Change details"),
                        MB_OK | MB_ICONINFORMATION);
            busy = false;
            return;
        }
        if (t.act == NewCategory) {
            nameDialog();
            return;
        }
        if (t.act == ReviewNew || t.act == MarkRead) {
            if (t.act == MarkRead)
                unread.clear();
            act({OpenGroup, unread.empty() ? home : recent});
            return;
        }
        if (t.act == FoldAll && overview()) {
            if (motionAt)
                finishMotion();
            opened.fill(!anyOpen());
            offset = 0;
            updateRows();
            return;
        }
        if (t.act == Fold && overview() && t.i >= 0 && t.i < CategoryCount) {
            int k = t.i;
            if (motionAt)
                finishMotion();
            opened[k] = !opened[k];
            int y = groupY(k);
            if (opened[k])
                offset = std::max(offset, y + groupStep() + itemStep() - groupPage());
            offset = std::min(offset, y);
            updateRows();
            animate(k);
            focus = t;
            return;
        }
        if (t.act == OpenGroup || t.act == AllPins) {
            if (motionAt)
                finishMotion();
            section = t.act == AllPins ? allApps : t.i;
            model.filter = t.act == AllPins ? Model::Pinned : Model::All;
            if (!query.empty())
                SetWindowTextW(edit, L"");
            offset = 0;
            updateRows();
            notify(L"");
            return;
        }
        if (t.act == Clear) {
            SetWindowTextW(edit, L"");
            SetFocus(edit);
            return;
        }
        if (t.act == Filter) {
            model.filter = Model::Filter(t.i);
            offset = 0;
            updateRows();
            return;
        }
        if (t.act == Modify && t.i >= 0 && t.i < int(model.db.entries.size()) &&
            delays.get(model.db.entries[t.i].id())) {
            act({Desk, DelayTab});
            return;
        }
        if (t.act == Refresh) {
            snapshot.clear();
            cache.images.clear();
            model.identityCache.links.clear();
            model.identityCache.files.clear();
            if (preferences.failed && !model.demo && preferences.load()) {
                localize();
                applyTheme(night());
            }
            if (alertError && !model.demo) {
                watcher.stop();
                KillTimer(host, noticeDelay);
                if (loadAlerts() && reminders)
                    watcher.start();
                else {
                    unread.clear();
                    if (section == recent)
                        section = home;
                }
            }
            if (!model.demo) {
                if (reminders && !alertError)
                    watcher.retryMissing();
                if (model.journal.failed)
                    model.journal.start();
                incidentCount = 0;
                for (const auto& r : model.journal.records)
                    incidentCount += r.pending;
                if (timeline.active && (timeline.archive.failed || timeline.backup.failed)) {
                    auto dir = known(FOLDERID_LocalAppData);
                    if (!dir.empty())
                        timeline.start(dir + L"\\StartupTray", false);
                }
            }
            read();
            if (!full)
                placeQuick();
            if (!cache.unavailable)
                notify(partial() || cache.defer ? L"" : tr(L"已刷新", L"Refreshed"));
            return;
        }
        busy = true;
        DWORD ec = 0;
        Str message;
        if (t.act == Problem)
            errors();
        else if (t.act == RestoreItem && showingHistory()) {
            ec = model.restore(current(), t.i);
            if (!ec)
                offset = 0;
            message = tr(L"已恢复，并保存操作记录", L"Restored and recorded");
        } else if (t.act == Choose) {
            if (selected.empty()) {
                wchar_t buf[32768] = {};
                OPENFILENAMEW o{};
                o.lStructSize = sizeof(o);
                o.hwndOwner = details;
                o.lpstrFilter = tr(L"应用程序 (*.exe)\0*.exe\0\0", L"Applications (*.exe)\0*.exe\0\0");
                o.lpstrFile = buf;
                o.nMaxFile = 32768;
                o.lpstrTitle = tr(L"选择要在登录时启动的应用", L"Select an app to launch at sign-in");
                o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST | OFN_EXPLORER;
                static const HMODULE dialogs =
                    LoadLibraryExW(L"comdlg32.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
                auto choose = systemExport<decltype(&GetOpenFileNameW)>(dialogs, "GetOpenFileNameW");
                if (!choose)
                    ec = ERROR_PROC_NOT_FOUND;
                else if (choose(&o))
                    selected = buf;
            }
            if (!selected.empty()) {
                ec = model.addShortcut(details, selected);
                message = tr(L"已添加个人启动项", L"Added to your Startup folder");
                if (!ec) {
                    if (reminders && !model.history.empty())
                        watcher.sources[Personal].knownIds.insert(model.history.back().before.id());
                    model.filter = Model::All;
                    section = allApps;
                    SetWindowTextW(edit, L"");
                    offset = 0;
                }
            }
        } else if (t.act == Undo && !model.history.empty()) {
            ec = model.undo(current());
            message = tr(L"已撤销上次操作", L"Last change undone");
        } else if (t.i >= 0 && t.i < int(model.db.entries.size())) {
            Entry e = model.db.entries[t.i];
            if (t.act == Info)
                aboutEntry(e);
            if (t.act == PinIt) {
                bool was = model.pins.has(e);
                ec = model.pin(e);
                message = was ? tr(L"已取消置顶", L"Unpinned")
                              : tr(L"已置顶，并加入快捷面板", L"Pinned to the quick panel");
            } else if (t.act == Modify) {
                ec = model.toggle(current(), e);
                if (!ec)
                    animate(-1, e.id());
                message = e.state.enabled() ? tr(L"已关闭自启动", L"Startup disabled")
                                            : tr(L"已开启自启动", L"Startup enabled");
            }
        }
        if (!message.empty()) {
            if (t.act == PinIt)
                updateRows();
            else
                read();
            if (!full)
                placeQuick();
            if (ec && ec != ERROR_CANCELLED) {
                notify(explain(ec), true);
                MessageBoxW(current(), explain(ec).c_str(), L"StartupTray", MB_OK | MB_ICONWARNING);
            } else
                notify(ec ? explain(ec) : message);
        }
        busy = false;
    }
    void key(UINT vk, bool ctrl, bool shift) {
        if (busy)
            return;
        if (touring()) {
            tourKey(vk, shift);
            return;
        }
        if (vk == VK_F1 && !dragging() && drag < 0) {
            replayTour();
            return;
        }
        if (dragging()) {
            if (vk == VK_ESCAPE)
                cancelMove();
            return;
        }
        if (ctrl && vk == 'L') {
            act({Desk, LogTab});
            return;
        }
        if (ctrl && vk == 'T') {
            act({Desk});
            return;
        }
        if (ctrl && vk == VK_OEM_COMMA) {
            act({SettingsPage});
            return;
        }
        if (workspace() && (vk == VK_UP || vk == VK_DOWN || vk == VK_LEFT || vk == VK_RIGHT)) {
            if (vk == VK_UP || vk == VK_DOWN)
                roll(offset + (vk == VK_UP ? -1 : 1));
            else if (tab != NewTab && tab != AlertsTab && tab != SourcesTab)
                act({Desk, std::clamp(tab + (vk == VK_RIGHT ? 1 : -1), 0, int(LogTab))});
            return;
        }
        if (showingSettings() && (vk == VK_UP || vk == VK_DOWN || vk == VK_LEFT || vk == VK_RIGHT)) {
            const Action choices[] = {SetLanguage,   SetTheme,    ChooseAccent, ChooseDensity, ChooseGlass,
                                      SetStartPanel, AlertSwitch, SetHotkey,    HistoryPage};
            int index = -1;
            for (int i = 0; i < 9; ++i)
                if (focus.act == choices[i])
                    index = i;
            if (index < 0)
                index = 0;
            else if (vk == VK_UP || vk == VK_DOWN)
                index = std::clamp(index + (vk == VK_DOWN ? 1 : -1), 0, 8);
            const auto& p = preferences.value;
            int selected[] = {
                p.language, p.appearance, p.accent, int(p.compact), int(p.glass), int(p.openManager),
                -1,         -1,           -1};
            int at = selected[index];
            if (at >= 0 && focus.act == choices[index] && (vk == VK_LEFT || vk == VK_RIGHT))
                at = std::clamp(focus.i + (vk == VK_RIGHT ? 1 : -1), 0, index == 0 ? 3 : index >= 3 ? 1 : 2);
            focus = {choices[index], at};
            invalidate();
            return;
        }
        if (vk == VK_ESCAPE) {
            if (workspace() && tab == SourcesTab)
                act({Desk, AlertsTab});
            else if (full && !query.empty())
                act({Clear});
            else if (full && !overview())
                act({OpenGroup, home});
            else if (overview() && anyOpen())
                act({FoldAll});
            else if (full && registered)
                show(false);
            else
                hide();
        } else if (vk == VK_F5)
            act({Refresh});
        else if (ctrl && vk == 'H')
            act({HistoryPage});
        else if (ctrl && vk == 'F') {
            if (specialPage())
                act({OpenGroup, home});
            if (!full)
                show(true, false);
            SetFocus(edit);
            SendMessageW(edit, EM_SETSEL, 0, -1);
        } else if (ctrl && vk == 'Z')
            act({Undo});
        else if (vk == VK_NEXT || vk == VK_PRIOR)
            roll(offset + (vk == VK_NEXT ? scrollPage() : -scrollPage()));
        else if (vk == VK_UP || vk == VK_DOWN || (full && (vk == VK_LEFT || vk == VK_RIGHT))) {
            if (showingHistory()) {
                if (rows.empty())
                    return;
                auto it = std::find(rows.begin(), rows.end(), focus.i);
                int at = offset;
                if (it != rows.end() && (focus.act == RestoreItem || focus.act == HistoryInfo)) {
                    at = int(it - rows.begin()) + (vk == VK_UP ? -1 : vk == VK_DOWN ? 1 : 0);
                }
                at = std::clamp(at, 0, int(rows.size()) - 1);
                if (at < offset)
                    roll(at);
                else if (at >= offset + page)
                    roll(at - page + 1);
                int index = rows[at];
                focus = {vk == VK_RIGHT && availability[index] == Recovery::Ready ? RestoreItem : HistoryInfo,
                         index};
                invalidate();
                return;
            }
            if (overview()) {
                // Keep the two appearances of a pinned application independently addressable.
                struct Line {
                    int lane, y, h, base;
                };
                vector<Line> lines;
                int at = -1, col = 0;
                auto append = [&](int k, int y, int h, int j, const vector<int>& list) {
                    if (j < 0) {
                        if (focus == Target{Fold, k})
                            at = int(lines.size());
                    } else if (focus.lane == k &&
                               (focus.act == Info || focus.act == Modify || focus.act == PinIt)) {
                        for (int i = j; i < j + 4 && i < int(list.size()); ++i)
                            if (list[i] == focus.i) {
                                at = int(lines.size());
                                col = i - j;
                            }
                    }
                    lines.push_back({k, y, h, j});
                };
                if (!rows.empty())
                    append(-1, 0, 0, 0, rows);
                for (int k = 0; k < CategoryCount; ++k) {
                    if (!showGroup(k))
                        continue;
                    append(k, groupY(k), groupStep(), -1, groups[k]);
                    if (opened[k])
                        for (int j = 0; j < int(groups[k].size()); j += 4)
                            append(k, groupY(k) + groupStep() + j / 4 * itemStep(), itemStep(), j, groups[k]);
                }
                if (lines.empty())
                    return;
                if (vk == VK_DOWN)
                    ++at;
                if (vk == VK_UP)
                    --at;
                auto line = lines[std::clamp(at, 0, int(lines.size()) - 1)];
                if (line.lane >= 0) {
                    if (line.y < offset)
                        roll(line.y);
                    else if (line.y + line.h > offset + groupPage())
                        roll(line.y + line.h - groupPage());
                }
                if (line.base < 0) {
                    focus = {Fold, line.lane};
                    if ((vk == VK_RIGHT && !opened[line.lane]) || (vk == VK_LEFT && opened[line.lane]))
                        act(focus);
                } else {
                    auto& list = line.lane < 0 ? rows : groups[line.lane];
                    if (vk == VK_LEFT)
                        --col;
                    if (vk == VK_RIGHT)
                        ++col;
                    int index = list[std::min(int(list.size()) - 1, line.base + std::clamp(col, 0, 3))];
                    focus = {model.db.entries[index].writable() ? Modify : Info, index, line.lane};
                }
                invalidate();
                return;
            }
            auto it = std::find(rows.begin(), rows.end(), focus.i);
            if (rows.empty())
                return;
            int k = offset * columns();
            if (it != rows.end() && (focus.act == Modify || focus.act == Info || focus.act == PinIt)) {
                k = int(it - rows.begin());
                if (vk == VK_LEFT && k % columns() != 0)
                    --k;
                if (vk == VK_RIGHT && k % columns() != columns() - 1 && k + 1 < int(rows.size()))
                    ++k;
                if (vk == VK_UP && k >= columns())
                    k -= columns();
                if (vk == VK_DOWN && k / columns() + 1 < lineCount())
                    k = std::min(k + columns(), int(rows.size()) - 1);
            }
            int line = k / columns();
            if (line < offset)
                roll(line);
            if (line >= offset + page)
                roll(line - page + 1);
            int idx = rows[k];
            focus = {model.db.entries[idx].writable() ? Modify : Info, idx};
            invalidate();
        } else if (vk == VK_TAB) {
            vector<Target> order;
            for (const auto& r : regions)
                if (r.t.act != Scroll && std::find(order.begin(), order.end(), r.t) == order.end())
                    order.push_back(r.t);
            if (order.empty())
                return;
            auto it = std::find(order.begin(), order.end(), focus);
            int n = int(order.size()), at = it == order.end() ? (shift ? 0 : -1) : int(it - order.begin());
            focus = order[(at + (shift ? -1 : 1) + n) % n];
            invalidate();
        } else if (vk == VK_SPACE || vk == VK_RETURN)
            act(focus);
    }
};
} // namespace st

#include "desk_actions.hpp"

#include "config_actions.hpp"
