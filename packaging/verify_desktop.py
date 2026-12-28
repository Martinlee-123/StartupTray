"""Exercise the installed executable in the same disposable VM as the MSI tests."""
import ctypes as c
from ctypes import wintypes as w
import os
import subprocess
import time


def check_tray(exe):
    if not (os.environ.get("RUNNER_ENVIRONMENT") == "github-hosted" and
            os.environ.get("GITHUB_REPOSITORY") == "Martinlee-123/StartupTray" and
            os.environ.get("GITHUB_ACTIONS") == "true"):
        raise RuntimeError("This check is for GitHub-hosted Windows only")
    ui = c.WinDLL("user32", use_last_error=True)
    ui.GetWindowThreadProcessId.argtypes = [w.HWND, c.POINTER(w.DWORD)]
    ui.PostMessageW.argtypes = [w.HWND, w.UINT, w.WPARAM, w.LPARAM]
    ui.IsWindowVisible.argtypes = [w.HWND]
    ui.GetClassNameW.argtypes = [w.HWND, w.LPWSTR, c.c_int]
    ui.GetWindowTextW.argtypes = [w.HWND, w.LPWSTR, c.c_int]
    callback = c.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)

    class Icon(c.Structure):
        _fields_ = [("size", w.DWORD), ("window", w.HWND), ("number", w.UINT), ("guid", c.c_byte * 16)]

    def owner(hwnd):
        pid = w.DWORD()
        ui.GetWindowThreadProcessId(hwnd, c.byref(pid))
        return pid.value

    def find(name, title="", visible=True):
        matches = []

        @callback
        def collect(hwnd, _):
            if owner(hwnd) == proc.pid and (not visible or ui.IsWindowVisible(hwnd)):
                kind, text = c.create_unicode_buffer(128), c.create_unicode_buffer(256)
                ui.GetClassNameW(hwnd, kind, len(kind))
                ui.GetWindowTextW(hwnd, text, len(text))
                if kind.value == name and title in text.value:
                    matches.append(hwnd)
            return True
        ui.EnumWindows(collect, 0)
        return next(iter(matches), None)

    def wait(label, predicate):
        until = time.monotonic() + 15
        while time.monotonic() < until and proc.poll() is None:
            result = predicate()
            if result:
                print("PASS", label, flush=True)
                return result
            time.sleep(.1)
        raise RuntimeError(f"Timed out: {label}, exit={proc.poll()}")

    def post(message, data=0):
        if owner(host) != proc.pid or not ui.PostMessageW(host, message, 0, data):
            raise RuntimeError("Cannot signal the installed test process")

    def located():
        icon = Icon(c.sizeof(Icon), host, 1)
        rect = w.RECT()
        return c.windll.shell32.Shell_NotifyIconGetRect(c.byref(icon), c.byref(rect)) == 0

    for attempt in range(2):
        proc = subprocess.Popen([str(exe), "--tray"])
        try:
            host = wait("silent tray host", lambda: find("StartupTray.Host.2026.1", visible=False))
            wait("registered notification icon with a shell location", located)
            view = "StartupTray.View.2026.1"
            if find(view):
                raise RuntimeError("Silent login unexpectedly showed a panel")
            # Target only our own host. No system-wide input or Explorer restart.
            if attempt == 0:
                post(0x8000 + 11, 0x7B)
                wait("right-click notification opens the native menu", lambda: find("#32768"))
                post(0x1F)
                wait("menu dismissed", lambda: not find("#32768"))
            post(0x8000 + 11, 0x202)
            wait("tray notification opens quick panel", lambda: find(view))
            subprocess.run([str(exe), "--details"], check=True, timeout=15)
            wait("single instance shows RC 2 manager", lambda: find(view, "RC 2"))
            post(0x10)
            if proc.wait(timeout=15):
                raise RuntimeError("Unexpected tray exit code")
            print("PASS isolated tray startup and exit", attempt + 1, flush=True)
        finally:
            if proc.poll() is None:
                proc.kill()
                proc.wait()
