"""Run a hidden copy of the packaged executable in sample mode only."""
import ctypes as c
from ctypes import wintypes as w
from pathlib import Path
import subprocess
import sys
import time

ui = c.WinDLL("user32", use_last_error=True)
H = w.HWND
ui.GetDlgItem.argtypes = [H, c.c_int]
ui.GetDlgItem.restype = H
ui.GetWindowThreadProcessId.argtypes = [H, c.POINTER(w.DWORD)]
ui.GetWindowTextW.argtypes = [H, w.LPWSTR, c.c_int]
ui.GetWindowLongW.argtypes = [H, c.c_int]
ui.PostMessageW.argtypes = [H, w.UINT, w.WPARAM, w.LPARAM]
ui.GetClientRect.argtypes = [H, c.POINTER(w.RECT)]
ui.SendMessageTimeoutW.argtypes = [H, w.UINT, w.WPARAM, w.LPARAM, w.UINT, w.UINT, c.c_void_p]
ui.GetDpiForWindow.argtypes = [H]
callback = c.WINFUNCTYPE(w.BOOL, H, w.LPARAM)
ui.SetProcessDpiAwarenessContext(c.c_void_p(-4))

def pid(window):
    number = w.DWORD()
    ui.GetWindowThreadProcessId(window, c.byref(number))
    return number.value

def check(proc):
    found = []
    @callback
    def collect(hwnd, _):
        if pid(hwnd) == proc.pid and ui.GetDlgItem(hwnd,18):
            found.append(hwnd)
        return True
    until = time.monotonic()+10
    while not found and time.monotonic() < until:
        if proc.poll() is not None:
            raise RuntimeError("Early exit "+str(proc.returncode))
        ui.EnumWindows(collect, 0)
        time.sleep(.1)
    if not found:
        raise RuntimeError("No demo window")
    hwnd = found[0]
    def send(msg,key=0,pos=0):
        if pid(hwnd)!=proc.pid or not ui.SendMessageTimeoutW(hwnd,msg,key,pos,2,4000,None):
            raise RuntimeError("Not responding")
    try:
        send(0)
        title=c.create_unicode_buffer(256)
        ui.GetWindowTextW(hwnd,title,len(title))
        assert "Demo" in title.value or "\u6f14\u793a" in title.value, "Wrong title"
        edit=ui.GetDlgItem(hwnd,18)
        def has_edit():
            return bool(ui.GetWindowLongW(edit,-16)&0x10000000)
        assert not has_edit(), "First-run tour missing"
        for key in [0x27,0x25,0x27,0x27,0x27,0x27,0x27]:
            send(0x100,key)
            send(0xf)
            assert not has_edit(), "Tour ended too early"
        send(0x100,0x0d)
        assert has_edit(), "Tour did not finish"
        send(0x100,0x70)
        assert not has_edit(), "F1 did not replay the tour"
        send(0x100,0x1b)
        assert has_edit(), "Escape did not restore search"
        print("PASS automatic demo tour, six steps, Back, Finish, F1 and Escape")
        rect=w.RECT()
        ui.GetClientRect(hwnd,c.byref(rect))
        dpi=ui.GetDpiForWindow(hwnd)
        assert 'Beta 10' in title.value
        width=round(rect.right*96/dpi)
        height=round(rect.bottom*96/dpi)
        rail=(196 if width>=1060 else 176) if width>=844 and height>=500 else 0
        pitch=max(28,min(47,(height-(226 if height>=573 else 152))//12))
        first=108 if height>=573 else 69
        def click_dip(x, y):
            ui.InvalidateRect(H(hwnd),None,False)
            send(0xf)
            px=round(x*dpi/96) if x>=0 else rect.right+round(x*dpi/96)
            pos=px | (round(y*dpi/96)<<16)
            send(0x201,1,pos)
            send(0x202,0,pos)
        if rail:
            click_dip(78,height-66-pitch//2)
        else:
            click_dip(-73,28)
        assert not has_edit(), "Settings did not open"
        for x,y in [(-254,height-22),(-167,height-22),(-288,29)]:
            click_dip(x,y)
            assert not has_edit(), "Demo transfer or check changed the current view"
        print("PASS demo import/export and version controls stay offline and responsive")
        send(0x100,0x1b)
        assert has_edit(), "Manager did not reopen"
        if rail:
            click_dip(45,height-35)
            click_dip(rail-45,height-35)
            click_dip(78,first+2*pitch+pitch//2)
        else:
            click_dip(-272,75)
        assert not has_edit(), "Toolbox did not open"
        for i in (1,2,3,4,5,0):
            if rail:
                tools=first+3*pitch+(40 if height>=573 else 5)
                y=[first+2*pitch,tools,tools+pitch,tools+2*pitch,height-2*pitch-66,tools+4*pitch][i]
                click_dip(78,y+pitch//2)
            else:
                click_dip(24+round((width-48)*(i+.5)/6),78)
            assert not has_edit(), "Toolbox tab left unexpectedly"
        profile_pitch=min(101,(width-rail-328)//4)
        click_dip(rail+20+3*profile_pitch+profile_pitch//2,127)
        click_dip(rail+20+profile_pitch+profile_pitch//2,127)
        if rail:
            click_dip(78,tools+3*pitch+pitch//2)
            assert not has_edit(), "Notification center did not open"
            click_dip(rail+160,60+min(95,(height-105)//4)+25)
            assert not has_edit(), "Re-enabled event filter did not open"
        send(0x100,0x1b)
        assert has_edit(), "Manager did not reopen after Toolbox"
        if rail and height>=550:
            click_dip(-110,115)
        elif rail:
            click_dip(-267-max(185,min(292,(width-rail)-458)),35)
        else:
            click_dip(-277,28)
        assert not has_edit(), "New-app review did not open"
        click_dip(-165,128)
        assert has_edit(), "Keeping the example did not return to the manager"
        print("PASS release --demo, title, settings, toolbox tabs, custom, gaming, new app and Keep")
    finally:
        if pid(hwnd)==proc.pid:
            ui.PostMessageW(hwnd,0x10,0,0)
    assert proc.wait(timeout=8)==0
    print("PASS clean exit")

if __name__=="__main__":
    exe=Path(sys.argv[1]).resolve(strict=True)
    info=subprocess.STARTUPINFO()
    info.dwFlags|=subprocess.STARTF_USESHOWWINDOW
    info.wShowWindow=subprocess.SW_HIDE
    check(subprocess.Popen([str(exe),"--demo"],startupinfo=info))
