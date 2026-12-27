#pragma once
namespace st {
inline bool Client::applyConfig(const PortableConfig& next) {
    if (!next.valid())
        return false;
    if (!model.demo) {
        if (preferences.failed || alertError || model.pinError || model.categoryError || modeProblem)
            return false;
        ConfigTransaction transaction;
        auto& prefs = preferences.storage;
        if (!transaction.stage(prefs, next.prefs.encodePrefs()) ||
            !transaction.stage(layoutMode, {next.simple ? L"V|simple" : L"V|pro"}) ||
            !transaction.stage(alertPreference, next.alerts ? vector<Str>{} : vector<Str>{L"0|off"}) ||
            !transaction.stage(model.pins, next.pins) || !transaction.stage(model.assignments, next.groups))
            return false;
        Str backup = prefs.path.substr(0, prefs.path.find_last_of(L'\\')) + L"\\before-import.stcfg";
        if (!config().save(backup))
            return false;
        auto status = transaction.commit();
        if (status != ConfigTransaction::Ok) {
            if (status == ConfigTransaction::Incomplete)
                preferences.failed = model.pinError = model.categoryError = alertError = modeProblem = true;
            return false;
        }
        SavedNames last;
        last.path = prefs.path + L".last-good";
        preferences.backupFailed = !last.save(prefs.ids);
        preferences.recovered = false;
    } else {
        model.pins.ids = next.pins;
        model.pins.configured = true;
        model.assignments.ids = next.groups;
    }
    if (reminders != next.alerts && !model.demo) {
        watcher.stop();
        KillTimer(host, noticeDelay);
        if (next.alerts)
            watcher.start();
        else
            unread.clear();
    }
    preferences.value = next.prefs;
    simple = next.simple;
    reminders = next.alerts;
    // Old UI undo records would put the previous groups or pins back in the new configuration.
    auto& undo = model.history;
    undo.erase(
        std::remove_if(undo.begin(), undo.end(),
                       [](const Event& e) { return e.type == Event::Pin || e.type == Event::Assignment; }),
        undo.end());
    pendingGroup = -1;
    snapshot.clear();
    localize();
    applyTheme(night());
    updateRows();
    return true;
}
inline void Client::transferConfig(Action action) {
    bool reset = action == ResetConfig, exporting = action == ExportConfig;
    if (model.demo && !reset) {
        notify(tr(L"演示模式不读写配置文件", L"File transfer is off in Demo."));
        return;
    }
    if (!model.demo &&
        (preferences.failed || alertError || model.pinError || model.categoryError || modeProblem)) {
        notify(tr(L"请先处理设置读取异常", L"Resolve settings errors first."), true);
        return;
    }
    busy = true;
    struct Release {
        bool& flag;
        ~Release() { flag = false; }
    } release{busy};
    PortableConfig next;
    if (reset) {
        Pins defaults;
        defaults.initial(model.db);
        next.pins = defaults.ids;
    } else {
        static auto lib = LoadLibraryExW(L"comdlg32.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        auto choose = systemExport<decltype(&GetOpenFileNameW)>(lib, exporting ? "GetSaveFileNameW"
                                                                               : "GetOpenFileNameW");
        if (!choose) {
            notify(tr(L"文件对话框不可用", L"File dialog unavailable."), true);
            return;
        }
        wchar_t file[32768]{};
        if (exporting)
            wcscpy_s(file, L"StartupTray.stcfg");
        OPENFILENAMEW o{sizeof(o)};
        o.hwndOwner = details;
        o.lpstrFilter = L"StartupTray (*.stcfg)\0*.stcfg\0\0";
        o.lpstrDefExt = L"stcfg";
        o.lpstrFile = file;
        o.nMaxFile = 32768;
        o.lpstrTitle = exporting ? tr(L"导出配置（含应用名称）", L"Export settings including app names")
                                 : tr(L"导入配置", L"Import settings");
        o.Flags = OFN_EXPLORER | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST | OFN_DONTADDTORECENT |
                  (exporting ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
        if (!choose(&o))
            return;
        if (exporting) {
            if (config().save(file))
                notify(tr(L"配置已导出，请妥善保管", L"Settings exported. Keep the file private."));
            else
                notify(tr(L"导出失败，请检查路径和 .stcfg 扩展名", L"Export failed. Check the .stcfg path."),
                       true);
            return;
        }
        if (!PortableConfig::load(file, next)) {
            notify(tr(L"配置不兼容或已损坏，未修改设置", L"Invalid settings file. Nothing changed."), true);
            return;
        }
    }
    Str summary =
        reset ? tr(L"恢复默认界面、提醒、常用应用和分类？", L"Reset appearance, alerts, pins and groups?")
              : tr(L"将替换界面、提醒、常用应用和分类。常用应用数量为 ",
                   L"Replace appearance, alerts, pins and groups. Imported pins: ") +
                    to_wstring(next.pins.size());
    if (reset && !model.demo && model.db.incomplete)
        summary += tr(L"\n启动清单不完整，默认常用应用将从可读取的项目中选择。",
                      L"\nThe scan is incomplete. Default pins will use readable apps.");
    summary += tr(L"\n\n不修改 Windows 启动开关、延迟计划、全局快捷键和操作历史。",
                  L"\n\nStartup switches, delays, global shortcut and startup history are unchanged.");
    if (!model.demo)
        summary += tr(L"\n当前配置会备份到 %LOCALAPPDATA%\\StartupTray\\before-import.stcfg。",
                      L"\nSettings will be backed up to %LOCALAPPDATA%\\StartupTray\\before-import.stcfg.");
    if (!confirmAction(reset ? tr(L"恢复默认", L"Reset defaults") : tr(L"导入配置", L"Import settings"),
                       summary))
        return;
    if (!applyConfig(next)) {
        notify(tr(L"写入失败，请核对配置和备份", L"Write failed. Check settings and backup."), true);
        return;
    }
    notify(reset ? tr(L"已恢复默认设置", L"Default settings restored.")
                 : tr(L"配置已导入", L"Settings imported."));
}
inline void Client::checkVersion() {
    if (model.demo) {
        notify(tr(L"演示模式不会联网，当前为 Beta 10", L"Offline demo. Version 0.9.11 Beta 10."));
        return;
    }
    if (updateStatus == UpdateStatus::Newer) {
        openRelease();
        return;
    }
    if (updateCheck.handle) {
        notify(tr(L"正在检查更新…", L"Checking for updates…"));
        return;
    }
    busy = true;
    bool go = confirmAction(
        tr(L"版本与更新", L"Version and updates"),
        tr(L"StartupTray 0.9.11 Beta 10（未签名）\n\n现在访问 GitHub 检查正式版与测试版？"
           L"只获取公开版本信息，不上传应用清单，不自动下载安装。",
           L"StartupTray 0.9.11 Beta 10 (unsigned)\n\nCheck GitHub for stable and beta versions?"
           L" No app list is sent. Nothing will be installed."));
    busy = false;
    if (!go)
        return;
    if (!updateCheck.start() || !SetTimer(host, UpdateCheck::timer, 120, nullptr)) {
        updateCheck.close();
        updateStatus = UpdateStatus::Unknown;
        notify(tr(L"无法启动更新检查", L"Unable to check for updates."), true);
    } else {
        updateStatus = UpdateStatus::Checking;
        notify(updateSummary());
    }
}
inline void Client::checkFinished() {
    if (busy || !updateCheck.handle)
        return;
    bool ready = WaitForSingleObject(updateCheck.handle, 0) == WAIT_OBJECT_0;
    if (!ready && GetTickCount64() - updateCheck.started < 22000)
        return;
    if (host)
        KillTimer(host, UpdateCheck::timer);
    const auto result = ready && updateCheck.state ? *updateCheck.state : UpdateCheck::Result{};
    updateCheck.close();
    const bool newer = result.latest.valid() && result.latest.parts > Version::parse("v0.9.11-beta.10").parts;
    availableVersion = newer ? result.latest.label() : L"";
    limitedCheck = !result.complete;
    stableLink = result.stablePage;
    updateStatus = newer             ? UpdateStatus::Newer
                   : result.complete ? UpdateStatus::Current
                                     : UpdateStatus::Unknown;
    // Keep the result for this session. Never steal focus if the user has moved on.
    if (!showingSettings() || !IsWindowVisible(details) || GetForegroundWindow() != details) {
        if (details)
            InvalidateRect(details, nullptr, FALSE);
        return;
    }
    notify(updateSummary());
    if (newer)
        openRelease();
}
inline void Client::openRelease() {
    busy = true;
    if (confirmAction(tr(L"版本与更新", L"Version and updates"),
                      updateSummary() +
                          tr(L"\n\n在浏览器打开项目页？", L"\n\nOpen the project in your browser?"))) {
        auto link = stableLink ? L"https://github.com/Martinlee-123/StartupTray/releases/latest"
                               : L"https://github.com/Martinlee-123/StartupTray";
        if (INT_PTR(ShellExecuteW(details, L"open", link, nullptr, nullptr, SW_SHOWNORMAL)) <= 32)
            notify(tr(L"打开网页失败", L"Unable to open the page."), true);
    }
    busy = false;
}
} // namespace st
