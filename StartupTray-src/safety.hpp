#pragma once
#include "history.hpp"
#include "categories.hpp"
namespace st {
// The built-in safety checks never depend on manual category labels.
inline bool sensitiveSwitch(const Entry& e, const Approval& target) {
    auto rule = classify(e);
    if (rule.group == Security || rule.group == System)
        return true;
    if (!target.enabled())
        return false;
    Str path = e.identity.target.empty() ? (folder(e.src) ? e.cmd : executable(e.cmd)) : e.identity.target;
    Str file = lower(base(path));
    return rule.group == Unsorted || !local(path) || extension(path) != L".exe" ||
           file == L"powershell.exe" || file == L"pwsh.exe" || file == L"cmd.exe" ||
           file == L"rundll32.exe" || file == L"wscript.exe" || file == L"cscript.exe" ||
           file == L"mshta.exe" || file == L"pythonw.exe";
}
inline bool confirmSwitch(HWND owner, const Entry& entry, const Approval& after, ChangeKind action) {
    if (all(entry.src))
        return true; // The elevated helper verifies and confirms the exact machine item.
    if (action != ChangeKind::Restore && !sensitiveSwitch(entry, after))
        return true;
#ifdef STARTUPTRAY_TEST
    (void)owner;
    return true;
#else
    Str target = entry.identity.target.empty() ? (folder(entry.src) ? entry.cmd : executable(entry.cmd))
                                               : entry.identity.target;
    Str verb = after.enabled() ? tr(L"开启", L"enable") : tr(L"关闭", L"disable");
    Str message =
        (action == ChangeKind::Restore
             ? tr(L"恢复到先前的「", L"Restore the previous setting (") + verb + tr(L"」状态？", L")?")
             : tr(L"确认", L"Do you want to ") + verb + tr(L"此项的开机启动？", L" this startup item?"));
    message += L"\n\n" + clean(entry.name).substr(0, 160) + L"\n" + label(entry.src) + L"\n" +
               clean(target).substr(0, 420);
    auto group = classify(entry).group;
    if (group == Security || group == System)
        message += tr(L"\n\n该项目可能与安全防护或设备功能有关。",
                      L"\n\nThis item may control security or device features.");
    else if (sensitiveSwitch(entry, after))
        message += tr(L"\n\n请核对启动目标及来源，仅启用你信任的项目。",
                      L"\n\nCheck the target and source. Only enable items you trust.");
    message += tr(L"\n\n修改前会保存当前开关状态。", L"\n\nThe current setting will be backed up first.");
    return MessageBoxW(owner, message.c_str(), tr(L"StartupTray · 确认修改", L"StartupTray · Confirm change"),
                       MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING) == IDYES;
#endif
}
inline DWORD removeCreatedLink(HWND owner, HistoryStore& store, const Entry& e, const Digest& expected) {
#ifdef STARTUPTRAY_TEST
    if (!testRoot || testFolder.empty() || known(FOLDERID_Startup) != testFolder)
        return ERROR_ACCESS_DENIED;
    (void)owner;
#endif
    if (e.src != Personal || extension(e.name) != L".lnk" || e.stamp.empty() || !local(e.cmd) ||
        e.name.find_first_of(L"\\/:") != Str::npos || e.cmd != known(FOLDERID_Startup) + L"\\" + e.name ||
        !(e.state == Approval{}) || e.protectedItem())
        return ERROR_REVISION_MISMATCH;
    auto matches = [&]() {
        Digest d{};
        return fileStamp(e.cmd) == e.stamp && getApproval(e.src, e.name) == e.state && fingerprint(e, d) &&
               d == expected;
    };
    if (!matches())
        return ERROR_REVISION_MISMATCH;
#ifndef STARTUPTRAY_TEST
    Str msg = tr(L"撤销添加「", L"Undo adding “") + clean(e.name) +
              tr(L"」？\n\n只移除本工具创建的个人启动快捷方式，保留原应用。\n\n",
                 L"”?\n\nOnly the shortcut created by StartupTray in your Startup folder will be removed. "
                 L"The app itself will be kept.\n\n") +
              clean(e.cmd) +
              tr(L"\n\n移除后如需重新添加，请使用「＋ 添加」。", L"\n\nUse + Add to add it again.");
    if (MessageBoxW(owner, msg.c_str(), tr(L"StartupTray · 撤销添加", L"StartupTray · Undo add"),
                    MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING) != IDYES)
        return ERROR_CANCELLED;
#endif
    if (!matches())
        return ERROR_REVISION_MISMATCH;
    if (auto rc = store.begin(ChangeKind::Removed, e, {}, e.display))
        return rc;
    DWORD rc = 0;
    if (!matches())
        rc = ERROR_REVISION_MISMATCH;
    else if (!DeleteFileW(e.cmd.c_str()))
        rc = GetLastError();
    return store.finish(rc);
}
} // namespace st
