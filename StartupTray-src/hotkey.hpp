#pragma once
#include "model.hpp"
namespace st {
struct QuickKey {
    SavedNames storage;
    WORD value = 0;
    int live = 0;
    bool conflict = false, damaged = false, simulated = false;
    HWND host = nullptr;
    static bool valid(WORD code) {
        const int key = LOBYTE(code), m = HIBYTE(code);
        return code == 0 || (((key >= 'A' && key <= 'Z') || (key >= '0' && key <= '9')) &&
                             (m & HOTKEYF_CONTROL) && (m & (HOTKEYF_ALT | HOTKEYF_SHIFT)) &&
                             !(m & ~(HOTKEYF_CONTROL | HOTKEYF_SHIFT | HOTKEYF_ALT)));
    }
    Str name() const {
        Str result;
        if (damaged)
            return tr(L"读取异常", L"Load error");
        if (!value)
            return tr(L"未设置", L"Off");
        if (conflict)
            result = tr(L"冲突  ", L"Busy  ");
        result += L"Ctrl+";
        if (HIBYTE(value) & HOTKEYF_ALT)
            result += L"Alt+";
        if (HIBYTE(value) & HOTKEYF_SHIFT)
            result += L"Shift+";
        return result + wchar_t(LOBYTE(value));
    }
    void stop() {
        if (live)
            UnregisterHotKey(host, live);
        live = 0;
    }
    bool change(WORD code, bool persist = true) {
        if (!valid(code) || damaged)
            return false;
        if (value == code && live && !conflict)
            return true;
        int id = 0;
        if (code && !simulated) {
            id = live == 510 ? 511 : 510;
            UINT flags = MOD_CONTROL | MOD_NOREPEAT;
            if (HIBYTE(code) & HOTKEYF_ALT)
                flags |= MOD_ALT;
            if (HIBYTE(code) & HOTKEYF_SHIFT)
                flags |= MOD_SHIFT;
            if (!RegisterHotKey(host, id, flags, LOBYTE(code)))
                return false;
        }
        if (persist && !simulated && (!storage.unchanged() || !storage.save({L"k|" + to_wstring(code)}))) {
            if (id)
                UnregisterHotKey(host, id);
            return false;
        }
        stop();
        value = code;
        live = id;
        conflict = false;
        return true;
    }
    void start(HWND window, bool sample, Str path = {}) {
        host = window;
        simulated = sample;
        if (simulated)
            return;
        if (path.empty())
            storage.start(L"hotkey-v1.dat");
        else
            storage.path = path;
        damaged = !storage.load();
        if (damaged || !storage.configured)
            return;
        damaged = true;
        if (storage.ids.size() != 1 || storage.ids[0].size() > 7)
            return;
        auto v = storage.ids[0];
        int key = _wtoi(v.c_str() + 2);
        if (key < 0 || key > 65535 || !valid(WORD(key)) || v != L"k|" + to_wstring(key))
            return;
        damaged = false;
        value = WORD(key);
        conflict = !change(value, false);
    }
    static INT_PTR CALLBACK dialog(HWND h, UINT message, WPARAM w, LPARAM l) {
        auto key = reinterpret_cast<QuickKey*>(GetWindowLongPtrW(h, DWLP_USER));
        if (message == WM_INITDIALOG) {
            key = reinterpret_cast<QuickKey*>(l);
            SetWindowLongPtrW(h, DWLP_USER, l);
            SetWindowTextW(h, tr(L"快捷面板 · 全局快捷键", L"Quick panel · Global shortcut"));
            SetDlgItemTextW(h, 103,
                            tr(L"按 Ctrl + Alt 或 Ctrl + Shift，再加字母或数字",
                               L"Ctrl + Alt or Ctrl + Shift with a letter or digit"));
            SetDlgItemTextW(h, 105, tr(L"停用", L"Turn off"));
            SetDlgItemTextW(h, IDOK, tr(L"保存", L"Save"));
            SetDlgItemTextW(h, IDCANCEL, tr(L"取消", L"Cancel"));
            SendDlgItemMessageW(h, 106, HKM_SETHOTKEY, key->value, 0);
            if (key->simulated)
                SetDlgItemTextW(
                    h, 104,
                    tr(L"演示模式不会占用真实快捷键。", L"Demo mode will not register a system hotkey."));
            return TRUE;
        }
        if (message == WM_CLOSE || (message == WM_COMMAND && LOWORD(w) == IDCANCEL)) {
            EndDialog(h, IDCANCEL);
            return TRUE;
        }
        if (message == WM_COMMAND && key && (LOWORD(w) == IDOK || LOWORD(w) == 105)) {
            WORD code = LOWORD(w) == 105 ? 0 : WORD(SendDlgItemMessageW(h, 106, HKM_GETHOTKEY, 0, 0));
            if ((LOWORD(w) == IDOK && !code) || !valid(code) || !key->change(code)) {
                SetDlgItemTextW(h, 104,
                                tr(L"组合无效、被占用或写入失败。原设置已保留。",
                                   L"Invalid, in use or not saved. Previous key kept."));
                return TRUE;
            }
            EndDialog(h, IDOK);
            return TRUE;
        }
        return FALSE;
    }
};
} // namespace st
