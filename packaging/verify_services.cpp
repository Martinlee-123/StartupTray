// Integration check for a clean Windows runner. Compile against the published sources.
// Do not start the main loop, user preferences, history, delayed jobs or change notifications.
#define wWinMain StartupTrayUnusedMain
#include "main.cpp"
#undef wWinMain

int wmain() {
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
    using namespace st;
    UpdateCheck check;
    if (!check.start()) {
        std::puts("Unable to start the update check");
        return 1;
    }
    if (!createUI(GetModuleHandleW(nullptr), true))
        return 2;
    const bool added = app.addTray();
    NOTIFYICONIDENTIFIER id{};
    id.cbSize = sizeof(id);
    id.hWnd = app.host;
    id.uID = 1;
    RECT at{};
    const bool found = added && SUCCEEDED(Shell_NotifyIconGetRect(&id, &at));
    std::printf("Shell notification area: registration %s, location %s\n",
                added ? "ok" : "unavailable", found ? "ok" : "unavailable");
    if (!found || !app.restarted || !Shell_NotifyIconW(NIM_DELETE, &app.tray))
        return 5;
    app.registered = false;
    // Exercise the same notification Explorer sends. Only target our own window.
    SendMessageW(app.host, app.restarted, 0, 0);
    if (!app.registered || FAILED(Shell_NotifyIconGetRect(&id, &at)))
        return 6;
    std::puts("PASS re-registration after simulated TaskbarCreated");
    if (added) {
        Shell_NotifyIconW(NIM_DELETE, &app.tray);
        app.registered = false;
    }
    KillTimer(app.host, restoreTray);
    // Claim the key in a second window, then let StartupTray retry it. No persisted binding.
    HWND other = CreateWindowW(L"STATIC", L"", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr,
                               GetModuleHandleW(nullptr), nullptr);
    const WORD key = MAKEWORD('9', HOTKEYF_CONTROL | HOTKEYF_ALT | HOTKEYF_SHIFT);
    QuickKey quick;
    quick.host = app.host;
    if (!other || !RegisterHotKey(other, 775, MOD_CONTROL | MOD_SHIFT | MOD_ALT, '9') ||
        quick.change(key, false) || quick.live || !UnregisterHotKey(other, 775) ||
        !quick.change(key, false) || !quick.live)
        return 7;
    quick.stop();
    DestroyWindow(other);
    std::puts("PASS Windows hotkey conflict, retry and release");
    destroyUI();

    // Never output entry names, commands, or paths.
    const auto db = scan();
    std::printf("Read-only inventory: incomplete mask %lu, denied mask %lu, user Run error %lu\n",
                db.incomplete, db.denied, db.sourceError[User]);
    if (WaitForSingleObject(check.handle, 22000) != WAIT_OBJECT_0) {
        std::puts("Version request timed out");
        return 3;
    }
    const auto result = *check.state;
    if (!result.complete || result.latest.parts < Version::parse("v0.9.13-rc.2").parts) {
        std::puts("Could not verify both GitHub version sources");
        return 4;
    }
    std::printf("PASS live WinHTTP update check, newest version %ls\n", result.latest.label().c_str());
    Installer package(Installer::current());
    for (int attempt = 0; attempt < 4; ++attempt) {
        package.fetch();
        if (package.status == Installer::Untrusted)
            break;
        if (package.status != Installer::Corrupt && package.status != Installer::Network)
            break;
        Sleep(4000);
    }
    if (package.status != Installer::Untrusted) {
        std::printf("Unexpected package verification status %d\\n", int(package.status));
        return 8;
    }
    std::puts("PASS live MSI download, SHA-256 and unsigned update rejection without execution");
    return 0;
}
