#pragma once
#include "draw.hpp"
#include "timeline.hpp"
#include "audit.hpp"
#include "hotkey.hpp"
namespace st {
enum Action {
    None,
    Hide,
    Refresh,
    Manage,
    Back,
    Modify,
    PinIt,
    Info,
    Undo,
    Choose,
    Filter,
    Windows,
    Problem,
    Scroll,
    Clear,
    Tools,
    OpenGroup,
    AllPins,
    Fold,
    FoldAll,
    ReviewNew,
    MarkRead,
    NewCategory,
    HistoryPage,
    FilterHistory,
    RestoreItem,
    HistoryInfo,
    SettingsPage,
    SetLanguage,
    SetTheme,
    SetStartPanel,
    AlertSwitch,
    ChooseView,
    ShowFiltered,
    StartTour,
    TourNext,
    TourBack,
    TourSkip,
    TourSpot,
    SetHotkey,
    Desk,
    PreviewMinimal,
    ProfileMode,
    Choice,
    ApplyProfile,
    UndoProfile,
    AuditSwitch,
    Defer,
    Period,
    ReviewAllow,
    ReviewBlock,
    DismissGuide,
    ViewItem,
    PlanAlert,
    DayInfo,
    Capture,
    RecoverAll,
    InspectDelta,
    RevertDelta,
    SelectLog,
    ReadImpact,
    SortUsage,
    ChooseAccent,
    ChooseDensity,
    ChooseGlass,
    CheckRelease,
    ExportConfig,
    ImportConfig,
    ResetConfig
};
struct Target {
    Action act = None;
    int i = -1;
    int lane = -1;
    bool operator==(const Target& t) const { return act == t.act && i == t.i && lane == t.lane; }
    bool operator!=(const Target& t) const { return !(*this == t); }
};
struct Region {
    Target t;
    Box rect;
};
// A single bounded quick-panel bitmap. Never retain a DC or a selected GDI object.
struct QuickFrame {
    HBITMAP image = nullptr;
    vector<Str> key;
    vector<Region> hits;
    int y = 0, thumb = 0, span = 0;
#ifdef STARTUPTRAY_TEST
    unsigned reuses = 0;
#endif
    QuickFrame() = default;
    QuickFrame(const QuickFrame&) = delete;
    QuickFrame& operator=(const QuickFrame&) = delete;
    ~QuickFrame() { clear(); }
    void clear() {
        if (image)
            DeleteObject(image);
        image = nullptr;
        key.clear();
        hits.clear();
    }
    bool copy(HDC dc, int w, int h, bool save) {
        HDC mem = CreateCompatibleDC(dc);
        if (!mem)
            return false;
        auto old = SelectObject(mem, image);
        bool ok = false;
        if (old) {
            ok = BitBlt(save ? mem : dc, 0, 0, w, h, save ? dc : mem, 0, 0, SRCCOPY);
            SelectObject(mem, old);
        }
        DeleteDC(mem);
        return ok;
    }
};
struct Screen {
    QuickFrame snapshot;
    static constexpr UINT_PTR expireQuick = 713;
    Model model;
    IconCache cache;
    HWND quick = nullptr, details = nullptr, edit = nullptr;
    bool preview() const { return model.demo && model.sampleSession; }
    bool full = false, dark = false, busy = false, registered = false;
    UINT dpi = 96;
    HBRUSH editBrush = nullptr;
    HFONT editFont = nullptr;
    vector<Region> regions;
    vector<int> rows;
    static constexpr int home = -2, allApps = -1;
    static constexpr int recent = -3;
    static constexpr int past = -4;
    int section = home;
    bool showingHistory() const { return full && section == past; }
    static constexpr int settings = -5;
    enum class UpdateStatus { Idle, Checking, Current, Newer, Downloading, Blocked, Verified, Unknown };
    UpdateStatus updateStatus = UpdateStatus::Idle;
    Str availableVersion, blockReason;
    bool stableLink = false, limitedCheck = false;
    Str updateTitle() const {
        switch (updateStatus) {
        case UpdateStatus::Checking:
            return tr(L"正在检查…", L"Checking…");
        case UpdateStatus::Current:
            return tr(L"已是最新 · 再查", L"Up to date · Recheck");
        case UpdateStatus::Downloading:
            return tr(L"正在校验…", L"Verifying…");
        case UpdateStatus::Blocked:
            return tr(L"查看原因", L"Review issue");
        case UpdateStatus::Verified:
            return tr(L"确认安装", L"Review install");
        case UpdateStatus::Newer:
            return tr(L"查看新版 ↗", L"View update");
        case UpdateStatus::Unknown:
            return tr(L"检查失败 · 重试", L"Check failed · Retry");
        default:
            return tr(L"版本与更新", L"Version and updates");
        }
    }
    Str updateSummary() const {
        switch (updateStatus) {
        case UpdateStatus::Checking:
            return tr(L"正在检查 GitHub 版本…", L"Checking GitHub…");
        case UpdateStatus::Current:
            return tr(L"上次检查时已是最新版", L"Up to date at last check");
        case UpdateStatus::Downloading:
            return tr(L"正在下载并核对安装包…", L"Downloading and verifying…");
        case UpdateStatus::Blocked:
            return blockReason;
        case UpdateStatus::Verified:
            return tr(L"已核对签名 · 等待确认 ", L"Verified. Review ") + availableVersion;
        case UpdateStatus::Newer:
            return tr(L"发现新版 ", L"Available: ") + availableVersion +
                   (limitedCheck ? tr(L" · 部分来源不可用", L" · Partial check") : L"");
        case UpdateStatus::Unknown:
            return tr(L"暂时无法确认最新版本，请检查网络后重试",
                      L"Version unknown. Check your connection and retry.");
        default:
            return {};
        }
    }
    bool showingSettings() const { return full && section == settings; }
    static constexpr int desk = -6;
    enum Tab { ProfilesTab, HealthTab, DelayTab, TrendTab, GuideTab, LogTab, NewTab, AlertsTab, SourcesTab };
    int tab = ProfilesTab;
    QuickKey hotkey;
    Profiles profiles;
    Delays delays;
    Trend trend;
    Timeline timeline;
    int logFilter = 0;
    Audit audit;
    int usageOrder = 0; // Health priority, cumulative CPU, working set.
    int incidentCount = 0;
    int missing = 0, uncertain = 0;
    bool loginReady = false;
    SavedNames welcome, layoutMode;
    bool simple = false, modeProblem = false;
    int clientW = 0, rail = 0;
    bool hasBand() const { return overview() && rail && !simple && height >= 550; }
    Box searchBox() const {
        if (overview() && rail) {
            const int size = std::clamp(width - 458, 185, 292);
            return {width - 220 - size, 16, size, 39};
        }
        return {20, 56, editWidth(), 39};
    }
    bool control(Target t, Box b) {
        regions.push_back({t, b});
        return hover == t || focus == t || pressed == t;
    }
    void drawRail(Canvas& g, const Palette& p);
    void drawAlerts(Canvas& g, const Palette& p);
    void drawSources(Canvas& g, const Palette& p);
    void drawHeader(Canvas& g, const Palette& p);
    void drawQuickHeader(Canvas& g, const Palette& p);
    void drawApp(Canvas& g, const Palette& p, int idx, int j, bool hot);
    void appImage(Canvas& g, const Palette& p, int idx, int x, int y, int s);
    bool firstUse = false;
    static constexpr int tourCount = 6;
    int tourStep = -1;
    bool touring() const { return tourStep >= 0 && overview(); }
    Box spotlight{}, tipBox{};
    void drawTour(Canvas& g, const Palette& p);
    vector<Str> missingDelays;
    vector<bool> delaySupported, delayActive;
    bool workspace() const { return full && (section == desk || (section == recent && query.empty())); }
    bool specialPage() const { return showingHistory() || showingSettings() || workspace(); }
    void drawDesk(Canvas& g, const Palette& p);
    void refreshDesk();
    static constexpr UINT_PTR motionId = 705;
    ULONGLONG paintTime = 0;
#ifdef STARTUPTRAY_TEST
    ULONGLONG fixedFrame = 0;
#endif
    ULONGLONG motionAt = 0;
    int motionGroup = -1;
    Str motionItem;
    bool motionOpen = false;
    double progress() const {
        if (!motionAt)
            return 1;
        double t = std::min(1.0, double((paintTime ? paintTime : GetTickCount64()) - motionAt) / 150.0);
        return 1 - (1 - t) * (1 - t) * (1 - t);
    }
    void drawToggle(Canvas& g, int x, int y, const Entry& e, const Palette& p, COLORREF face) {
        if (auto r = delays.get(e.id())) {
            bool changed = !(e.state == r->after);
            g.round({x - 5, y - 2, 50, 26}, 7, p.soft);
            g.text(changed ? tr(L"核对", L"Review") : tr(L"延迟", L"Delay"), {x - 5, y - 2, 50, 26}, 12,
                   changed ? p.alert : p.active, true, DT_CENTER);
        } else
            g.toggle(x, y, e.state.enabled(), p, face, motionAt && motionItem == e.id() ? progress() : 1);
    }
    PreferenceFile preferences;
    bool reminders = true;
    bool alertError = false;
    bool night() const { return preferences.value.night(darkMode()); }
    void drawSettings(Canvas& g, const Palette& p);
    bool justReady = false;
    vector<Recovery> availability;
    void drawHistory(Canvas& g, const Palette& p);
    void paintScroll(Canvas& g, const Palette& p);
    std::set<Str> unread;
    int pinCount = 0;
    Model::Groups groups;
    int pendingGroup = -1;
    bool showGroup(int k) const { return !groups[k].empty() || (k == pendingGroup && model.validGroup(k)); }
    std::array<bool, CategoryCount> opened{};
    static constexpr UINT_PTR dragTimer = 281;
    struct Drop {
        int lane = -2, position = -1;
        Box mark;
        bool valid() const { return position >= 0; }
    };
    Target moving;
    int downX = 0, downY = 0, pointerX = 0, pointerY = 0;
    bool dragging() const { return moving.act == Info; }
    bool pinnedGrid() const {
        return full && !specialPage() && !overview() && query.empty() && model.filter == Model::Pinned;
    }
    void resetDrag() {
        if (details && dragging())
            KillTimer(details, dragTimer);
        moving = {};
        pressed = {};
        drag = -1;
    }
    int groupTop() const { return top() + rowH() + (height < 480 ? 24 : rail ? 42 : 35); }
    int groupStep() const {
        return preferences.value.compact          ? 42
               : height < 520                     ? 44
               : rail && height >= 610 && !simple ? 61
                                                  : 51;
    }
    int itemStep() const { return preferences.value.compact || simple || height < 610 ? 84 : rail ? 98 : 92; }
    int groupBottom() const { return height - (note.empty() ? 8 : 44); }
    int groupPage() const { return std::max(1, groupBottom() - groupTop()); }
    int groupY(int k) const;
    Box groupCard(int k, int j) const;
    void drawGroups(Canvas& g, const Palette& p);
    void drawDrag(Canvas& g, const Palette& p);
    Drop locateDrop(int x, int y) const;
    bool anyOpen() const {
        for (int k = 0; k < CategoryCount; ++k)
            if (opened[k] && !groups[k].empty())
                return true;
        return false;
    }
    int scrollStart() const { return overview() ? groupTop() : top(); }
    int scrollPage() const { return overview() ? groupPage() : page; }
    bool overview() const { return full && section == home && query.empty(); }
    int width = 0, height = 0, offset = 0, page = 0;
    int wheelDelta = 0;
    int drag = -1, scrollH = 0, scrollY = 0, scrollSpan = 0;
    Target hover, focus, pressed;
    Str query, note;
    bool fail = false;
    HWND current() const { return full ? details : quick; }
    int px(int u) const { return MulDiv(u, int(dpi), 96); }
    int dip(int u) const { return MulDiv(u, 96, int(dpi)); }
    // The accordion scrolls in logical pixels below the pinned row. Other views scroll by whole rows.
    int columns() const { return full && !specialPage() ? 4 : 1; }
    int lineCount() const { return (int(rows.size()) + columns() - 1) / columns(); }
    int maxOffset() const {
        return overview() ? std::max(0, groupY(CategoryCount) - groupPage())
                          : std::max(0, lineCount() - page);
    }
    int top() const {
        if (workspace())
            return tab == ProfilesTab ? 169 : tab == NewTab ? 98 : 150;
        return overview() ? (rail ? (hasBand() ? 208 : 115) : height < 480 ? 124 : 137) : (full ? 112 : 84);
    }
    int rowH() const {
        if (!full)
            return 50;
        if (workspace())
            return height < 520 ? 57 : 68;
        if (showingHistory())
            return 79;
        if (overview() && (preferences.value.compact || simple || height < 610))
            return 110;
        if (overview())
            return rail ? 126 : std::clamp((height - 170) / 3, 110, 128);
        return std::clamp((height - top() - bottom()) / std::max(1, page), 108, 158);
    }
    Box card(int pos) const {
        int gap = width < 740 ? 9 : 12, col = pos % columns();
        int span = width - 40 + gap;
        int x = 20 + span * col / columns();
        int end = 20 + span * (col + 1) / columns() - gap;
        return {x, top() + pos / columns() * rowH(), end - x, rowH() - gap};
    }
    int bottom() const {
        if (workspace())
            return 50;
        return showingHistory() ? 44 : full ? 61 : 56;
    }
    int quickHeight() const { return 84 + 56 + std::max(1, std::min(8, int(rows.size()))) * 50 + 5; }
    int editWidth() const { return std::max(130, width - (overview() ? 349 : 374)); }
    void invalidate() {
        if (current())
            InvalidateRect(current(), nullptr, FALSE);
    }
    void applyTheme(bool night) {
        dark = night;
        Palette p = theme(dark, preferences.value.accent);
        int backdrop = preferences.value.glass ? 2 : 1;
        if (details)
            setDwmAttribute(details, 38, &backdrop, sizeof(backdrop));
        if (quick && !motionAt) {
            auto style = GetWindowLongPtrW(quick, GWL_EXSTYLE);
            if (preferences.value.glass) {
                if (!(style & WS_EX_LAYERED))
                    SetWindowLongPtrW(quick, GWL_EXSTYLE, style | WS_EX_LAYERED);
                SetLayeredWindowAttributes(quick, 0, 241, LWA_ALPHA);
            } else if (style & WS_EX_LAYERED)
                SetWindowLongPtrW(quick, GWL_EXSTYLE, style & ~WS_EX_LAYERED);
        }
        if (editBrush)
            DeleteObject(editBrush);
        editBrush = CreateSolidBrush(p.surface);
        BOOL val = dark;
        if (details)
            setDwmAttribute(details, 20, &val, sizeof(val));
        if (quick)
            setDwmAttribute(quick, 20, &val, sizeof(val));
        if (edit)
            InvalidateRect(edit, nullptr, TRUE);
        invalidate();
    }
    void resetEditFont() {
        if (!edit)
            return;
        HFONT nf = makeFont(px(14), false);
        SendMessageW(edit, WM_SETFONT, WPARAM(nf), TRUE);
        if (editFont)
            DeleteObject(editFont);
        editFont = nf;
    }
    void layout(int w, int h) {
        clientW = w;
        rail = full && w >= 844 && h >= 500 ? (w >= 1060 ? 196 : 176) : 0;
        width = w - rail;
        height = h;
        int pitch = showingHistory() || workspace() ? rowH() : full ? (w < 740 ? 112 : 120) : 50;
        page = overview() ? 1 : std::max(1, (height - top() - bottom()) / pitch);
        offset = std::clamp(offset, 0, maxOffset());
        regions.clear();
        pressed = {};
        if (full && edit) {
            bool hidden = !(GetWindowLongPtrW(edit, GWL_STYLE) & WS_VISIBLE);
            const bool conceal = specialPage() || touring();
            if (conceal != hidden)
                ShowWindow(edit, conceal ? SW_HIDE : SW_SHOWNA);
            if (!conceal) {
                auto s = searchBox();
                MoveWindow(edit, px(rail + s.x + 36), px(s.y + 9), px(s.w - 64), px(23), TRUE);
            }
        }
    }
    void updateRows() {
        resetDrag();
        if (!workspace() || tab >= TrendTab)
            profiles.plan.clear();
        if (workspace())
            refreshDesk();
        else if (showingSettings()) {
            rows.clear();
            offset = 0;
        } else if (showingHistory()) {
            rows.clear();
            const auto& list = model.journal.records;
            availability.resize(list.size());
            for (int j = int(list.size()) - 1; j >= 0; --j) {
                availability[j] = model.journal.failed ? Recovery::Unavailable : list[j].status(model.db);
                if (!justReady || availability[j] == Recovery::Ready)
                    rows.push_back(j);
            }
        } else if (overview()) {
            groups = model.grouped();
            if (pendingGroup >= 0 && (!model.validGroup(pendingGroup) || !groups[pendingGroup].empty()))
                pendingGroup = -1;
            rows = model.visible(false);
            pinCount = int(rows.size());
            if (rows.size() > 4)
                rows.resize(4);
        } else
            rows = model.visible(full, query, query.empty() ? section : allApps);
        if (full && section == recent && query.empty()) {
            rows.erase(std::remove_if(rows.begin(), rows.end(),
                                      [&](int i) { return !unread.count(model.db.entries[i].id()); }),
                       rows.end());
        }
        if (full && edit && width > 0)
            layout(clientW, height);
        wheelDelta = 0;
        hover = {};
        focus = {};
        pressed = {};
        drag = -1;
        regions.clear();
        offset = std::clamp(offset, 0, maxOffset());
        invalidate();
    }
    Target hit(int x, int y) const {
        for (auto a = regions.rbegin(); a != regions.rend(); ++a)
            if (a->rect.contains(x, y))
                return a->t;
        return {};
    }
    void roll(int pos) {
        int next = std::clamp(pos, 0, maxOffset());
        if (offset != next) {
            offset = next;
            hover = {};
            focus = {};
            pressed = {};
            regions.clear();
            invalidate();
        }
    }
    Str sourceFraction() const {
        unsigned count = 0;
        for (int i = User; i <= Shared; ++i)
            if (!(model.db.incomplete & (1u << i)))
                ++count;
        return to_wstring(count) + L"/5";
    }
    Str scanSummary() const { return tr(L"已读来源 ", L"Sources read ") + sourceFraction(); }
    bool partial() const {
        return timeline.archive.failed || timeline.backup.failed || incidentCount || preferences.failed ||
               preferences.backupFailed || alertError || model.journal.failed || model.pinError ||
               model.categoryError || model.db.incomplete || !model.db.issues.empty();
    }
    // Build the key from current presentation data, never from the previous inventory.
    // Keep icons validated and restore hit regions together with their pixels.
    void paint(Canvas& g) {
        BITMAP bmp{};
        if (full || cache.placeholderOnly() || rail || (motionAt && !motionItem.empty()) || drag >= 0 ||
            hover.act != None || pressed.act != None || focus.act != None || !note.empty() || fail ||
            rows.size() > 64 || !GetObjectW(GetCurrentObject(g.dc, OBJ_BITMAP), sizeof(bmp), &bmp) ||
            bmp.bmWidth <= 0 || bmp.bmHeight <= 0 || 1LL * bmp.bmWidth * bmp.bmHeight > 524288) {
            paintContent(g);
            return;
        }
        offset = std::clamp(offset, 0, maxOffset());
        vector<Str> key;
        auto add = [&](int v) { key.push_back(to_wstring(v)); };
        add(bmp.bmWidth);
        add(bmp.bmHeight);
        add(bmp.bmBitsPixel);
        add(width);
        add(height);
        add(g.dpi);
        add(dark);
        add(preferences.value.accent);
        add(useEnglish);
        add(useTraditional);
        add(preview());
        add(firstUse);
        add(!model.history.empty());
        add(partial());
        add(model.db.incomplete);
        add(!model.db.issues.empty());
        add(model.journal.failed);
        add(preferences.failed || alertError);
        add(offset);
        add(page);
        add(int(rows.size()));
        int enabled = 0;
        for (int idx : rows)
            enabled += model.db.entries[idx].state.enabled();
        add(enabled);
        for (int j = offset; j < std::min(int(rows.size()), offset + page); ++j) {
            int idx = rows[j];
            const auto& e = model.db.entries[idx];
            add(idx);
            key.push_back(e.id());
            key.push_back(friendlyName(e));
            int group = model.group(e);
            add(group);
            key.push_back(model.labelFor(group));
            add(e.state.known());
            add(e.state.enabled());
            add(e.writable());
            const auto* delay = delays.get(e.id());
            add(delay ? (delay->after == e.state ? 1 : 2) : 0);
            key.push_back(to_wstring(cache.get(e, model.demo).serial));
        }
        int w = bmp.bmWidth, h = bmp.bmHeight;
        if (snapshot.image && snapshot.key == key && snapshot.copy(g.dc, w, h, false)) {
            regions = snapshot.hits;
            scrollY = snapshot.y;
            scrollH = snapshot.thumb;
            scrollSpan = snapshot.span;
#ifdef STARTUPTRAY_TEST
            ++snapshot.reuses;
#endif
            return;
        }
        snapshot.clear();
        paintContent(g);
        snapshot.image = CreateCompatibleBitmap(g.dc, w, h);
        if (snapshot.image && snapshot.copy(g.dc, w, h, true)) {
            snapshot.key = std::move(key);
            snapshot.hits = regions;
            snapshot.y = scrollY;
            snapshot.thumb = scrollH;
            snapshot.span = scrollSpan;
        } else
            snapshot.clear();
    }
    void paintContent(Canvas& g) {
        struct FrameClock {
            ULONGLONG& t;
            ~FrameClock() { t = 0; }
        } frameClock{paintTime};
        paintTime = GetTickCount64();
#ifdef STARTUPTRAY_TEST
        if (fixedFrame)
            paintTime = fixedFrame;
#endif
        auto p = theme(dark, preferences.value.accent);
        offset = std::clamp(offset, 0, maxOffset());
        const int w = width, h = height, b = h - bottom(), start = top(), rh = rowH();
        regions.clear();
        auto block = [&](Box box, Action a, int i = -1, bool fill = true) -> bool {
            Target target{a, i};
            regions.push_back({target, box});
            bool active = hover == target || focus == target || pressed == target;
            if (active && fill)
                g.round(box, 6, p.hover);
            if (focus == target)
                g.round({box.x + 4, box.y + box.h - 3, box.w - 8, 2}, 1, p.active);
            return active;
        };
        g.origin = rail;
        g.fill({0, 0, w + 2, h + 2}, p.bg);
        if (rail)
            drawRail(g, p);
        if (workspace()) {
            drawDesk(g, p);
            paintScroll(g, p);
            return;
        }
        if (showingSettings()) {
            drawSettings(g, p);
            return;
        }
        if (showingHistory()) {
            drawHistory(g, p);
            paintScroll(g, p);
            return;
        }
        if (full) {
            drawHeader(g, p);
            if (overview())
                drawGroups(g, p);
        } else
            drawQuickHeader(g, p);
        if (rows.empty()) {
            const Str blank =
                full ? (query.empty() && model.filter == Model::All
                            ? tr(L"未检测到可显示的启动项", L"No startup apps found")
                            : tr(L"没有匹配的启动项", L"No matching apps"))
                     : tr(L"可在详细管理中固定常用应用", L"Pin apps from the manager to see them here");
            if (overview() && !model.db.issues.empty() && model.db.entries.empty())
                g.text(tr(L"启动来源未读取完整，按 F5 重试", L"Incomplete scan. Press F5 to retry."),
                       {18, start, w - 36, rh}, 14, p.alert, false, DT_CENTER);
            else if (overview())
                g.text(tr(L"在分类中点击图钉，添加常用应用", L"Select a pin on an app card to add it here"),
                       {18, start, w - 36, rh}, 14, p.muted, false, DT_CENTER);
            else if (!full && !model.db.issues.empty())
                g.text(tr(L"部分来源未读取，点右上角刷新", L"Incomplete scan. Select Refresh."),
                       {18, start, w - 36, b - start}, 14, p.alert, false, DT_CENTER);
            else
                g.text(blank, {18, start, w - 36, b - start}, 14, p.muted, false, DT_CENTER);
        }
        const int first = overview() ? 0 : offset * columns();
        const int visible = std::min(page * columns(), std::max(0, int(rows.size()) - first));
        for (int j = 0; j < visible; j++) {
            int idx = rows[j + first];
            const bool hot = (hover.i == idx && hover.lane < 0 &&
                              (hover.act == Info || hover.act == PinIt || hover.act == Modify)) ||
                             focus == Target{Info, idx};
            drawApp(g, p, idx, j, hot);
        }
        paintScroll(g, p);
        if (full) {
            if (!note.empty()) {
                int y = height - 43;
                g.fill({0, y, w, 43}, p.bar);
                if (fail)
                    block({18, y + 2, w - 124, 38}, Problem);
                g.text(note, {22, y, w - 134, 42}, 13, fail ? p.alert : p.muted);
                if (!model.history.empty()) {
                    block({w - 100, y + 4, 80, 34}, Undo);
                    g.text(tr(L"撤销", L"Undo"), {w - 100, y + 4, 80, 34}, 13, p.active, true, DT_CENTER);
                }
            }
            if (dragging())
                drawDrag(g, p);
            if (touring())
                drawTour(g, p);
            return;
        }

        const int fy = b + bottom() / 2;
        int limit = w - 119, x = 18;
        if (!model.history.empty()) {
            block({limit - 49, fy - 17, 48, 34}, Undo);
            g.text(tr(L"撤销", L"Undo"), {limit - 49, fy - 17, 48, 34}, 13, p.active, true, DT_CENTER);
            limit -= 53;
        }
        const bool warning = partial() && note.empty();
        Str caption = note.empty()
                          ? (warning ? (model.journal.failed ? tr(L"备份不可用", L"Backup error")
                                                             : (preferences.failed || alertError
                                                                    ? tr(L"设置读取异常", L"Settings error")
                                                                    : tr(L"部分来源未读取", L"Partial scan")))
                                     : (preview() ? tr(L"仅影响示例", L"Samples only")
                                                  : tr(L"下次登录生效", L"Applies at next sign-in")))
                          : note;
        if (warning || fail) {
            block({x - 4, fy - 17, limit - x + 3, 34}, Problem);
            if (warning && model.db.incomplete && !model.journal.failed && !preferences.failed && !alertError)
                caption = scanSummary();
            else
                caption = tr(L"提示  ", L"Note  ") + caption;
        }
        if (firstUse && !warning && !fail && note.empty() && model.history.empty()) {
            block({x - 4, fy - 17, std::min(152, limit - x), 34}, StartTour);
            caption = tr(L"点这里看新手引导  →", L"Take the tour  →");
            g.stroke({w - 121, fy - 22, 112, 44}, p.active, 13, 1.6f, true);
        }
        g.text(caption, {x, fy - 18, limit - x, 36}, 12, (warning || fail) ? p.alert : p.muted);
        {
            bool hot = block({w - 116, fy - 18, 102, 36}, Manage, -1, false);
            g.round({w - 116, fy - 18, 102, 36}, 10, hot ? blend(p.active, p.ink, 16) : p.active);
            g.text(tr(L"详细管理", L"Manage"), {w - 111, fy - 18, 77, 36}, 13, p.accentText, true, DT_CENTER);
            g.arrow(w - 31, fy, p.accentText);
        }
    }
};
} // namespace st

#include "shell_view.hpp"
#include "board.hpp"
#include "tour_view.hpp"

#include "history_view.hpp"

#include "settings_view.hpp"

#include "desk_view.hpp"
