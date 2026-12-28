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
        notify(tr(L"演示模式不会联网，当前为 RC 2", L"Offline demo. Version 0.9.13 RC 2."));
        return;
    }
    if (updateStatus == UpdateStatus::Newer || updateStatus == UpdateStatus::Blocked ||
        updateStatus == UpdateStatus::Verified) {
        openRelease();
        return;
    }
    if (updateCheck.handle) {
        notify(updateSummary());
        return;
    }
    busy = true;
    bool go = confirmAction(
        tr(L"版本与更新", L"Version and updates"),
        tr(L"StartupTray 0.9.13 RC 2（未签名）\n\n现在访问 GitHub 检查正式版与候选版？"
           L"只获取公开版本信息，不上传应用清单，不自动下载安装。",
           L"StartupTray 0.9.13 RC 2 (unsigned)\n\nCheck GitHub for stable and candidate versions?"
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
    bool downloading = updateStatus == UpdateStatus::Downloading;
    if (!ready && GetTickCount64() - updateCheck.started < (downloading ? 90000 : 22000))
        return;
    if (host)
        KillTimer(host, UpdateCheck::timer);
    if (downloading)
        return finishDownload(ready);
    const auto result = ready && updateCheck.state ? *updateCheck.state : UpdateCheck::Result{};
    updateCheck.close();
    offered = result.latest;
    const bool newer = offered.valid() && offered.parts > Installer::current().parts;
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
inline void Client::finishDownload(bool done) {
    auto job = done ? std::static_pointer_cast<Installer>(updateCheck.state) : nullptr;
    updateCheck.close();
    verified.reset();
    updateStatus = UpdateStatus::Blocked;
    switch (job ? job->status : Installer::Network) {
    case Installer::Ready:
        verified = job;
        updateStatus = UpdateStatus::Verified;
        break;
    case Installer::Corrupt:
        blockReason = tr(L"文件或校验值异常，已停止", L"File or checksum error");
        break;
    case Installer::Untrusted:
        blockReason = tr(L"无法确认双方签名，已停止", L"Publisher not verified");
        break;
    case Installer::WrongProduct:
        blockReason = tr(L"安装包或版本不匹配", L"Wrong product or version");
        break;
    case Installer::NotInstalled:
        blockReason = tr(L"免安装版请手动更新", L"Update portable copy manually");
        break;
    default:
        blockReason = tr(L"下载失败或校验超时", L"Download failed or timed out");
    }
    if (details)
        InvalidateRect(details, nullptr, FALSE);
    if (showingSettings() && IsWindowVisible(details) && GetForegroundWindow() == details)
        openRelease();
}
inline void Client::openRelease() {
    if (model.demo || busy || updateCheck.handle)
        return;
    busy = true;
    const Str title = tr(L"版本与更新", L"Version and updates");
    bool browse = false;
    if (updateStatus == UpdateStatus::Verified && verified) {
        if (confirmAction(title,
                          updateSummary() + tr(L"\n\n安装包与当前程序的发布者证书一致。请先处理所有延迟启动计"
                                               L"划。现在退出 StartupTray 并打开 Windows 安装程序？",
                                               L"\n\nPublisher certificates match. Resolve delayed launches "
                                               L"first. Exit StartupTray and open Windows Installer?"))) {
            if (verified->launch())
                PostQuitMessage(0);
            else {
                blockReason = tr(L"无法启动安装程序", L"Installer could not start");
                updateStatus = UpdateStatus::Blocked;
            }
        } else
            updateStatus = UpdateStatus::Newer;
        verified.reset();
    } else if (updateStatus == UpdateStatus::Blocked) {
        browse = confirmAction(title, updateSummary() +
                                          tr(L"\n\n没有安装更新。当前程序和安装包都需要相同的受信任证书签名。"
                                             L"要打开 GitHub 发布页查看详情吗？",
                                             L"\n\nNothing installed. Both files require the same trusted "
                                             L"certificate. Open GitHub releases for details?"));
        updateStatus = UpdateStatus::Idle;
    } else if (updateStatus == UpdateStatus::Newer) {
        int choice = IDCANCEL;
#ifndef STARTUPTRAY_TEST
        Str prompt =
            updateSummary() +
            tr(L"\n\n是 · 从 GitHub 下载 MSI 并核对 SHA-256 和双方签名。Windows "
               L"可能联网检查证书。未签名版本无法在应用内安装。\n否 · 在浏览器查看发布页\n取消 · 稍后再说",
               L"\n\nYes: download the MSI from GitHub and check SHA-256 and signatures. Windows may check "
               L"certificates online. Unsigned builds cannot install updates.\nNo: view releases in "
               L"browser\nCancel: decide later");
        choice = MessageBoxW(details, prompt.c_str(), title.c_str(),
                             MB_YESNOCANCEL | MB_DEFBUTTON3 | MB_ICONQUESTION);
#endif
        if (choice == IDYES) {
            if (updateCheck.start(Installer::run, std::make_shared<Installer>(offered)) &&
                SetTimer(host, UpdateCheck::timer, 150, nullptr))
                updateStatus = UpdateStatus::Downloading;
            else {
                updateCheck.close();
                updateStatus = UpdateStatus::Unknown;
            }
            notify(updateSummary());
        }
        browse = choice == IDNO;
    }
    if (browse) {
        auto link = stableLink ? L"https://github.com/Martinlee-123/StartupTray/releases/latest"
                               : L"https://github.com/Martinlee-123/StartupTray/releases";
        if (INT_PTR(ShellExecuteW(details, L"open", link, nullptr, nullptr, SW_SHOWNORMAL)) <= 32)
            notify(tr(L"打开网页失败", L"Unable to open the page."), true);
    }
    busy = false;
    if (details)
        InvalidateRect(details, nullptr, FALSE);
}
} // namespace st
