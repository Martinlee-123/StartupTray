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
    if (added) {
        Shell_NotifyIconW(NIM_DELETE, &app.tray);
        app.registered = false;
    }
    KillTimer(app.host, restoreTray);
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
    if (!result.complete || result.latest.parts < Version::parse("v0.9.12-rc.1").parts) {
        std::puts("Could not verify both GitHub version sources");
        return 4;
    }
    std::printf("PASS live WinHTTP update check, newest version %ls\n", result.latest.label().c_str());
    return 0;
}
