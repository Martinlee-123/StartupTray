#pragma once
#include "model.hpp"
namespace st {
inline Str menuLabel(Str name) {
    for (size_t pos = 0; (pos = name.find(L'&', pos)) != Str::npos; pos += 2)
        name.insert(pos, 1, L'&');
    return name;
}
struct NameDialog {
    Model& model;
    int group;
    const Entry* move;
    bool creating;
    static INT_PTR CALLBACK proc(HWND h, UINT msg, WPARAM w, LPARAM l) {
        auto data = reinterpret_cast<NameDialog*>(GetWindowLongPtrW(h, DWLP_USER));
        if (msg == WM_INITDIALOG) {
            data = reinterpret_cast<NameDialog*>(l);
            SetWindowLongPtrW(h, DWLP_USER, l);
            SetWindowTextW(h, data->creating ? tr(L"新建分类", L"New category")
                                             : tr(L"重命名分类", L"Rename category"));
            SetDlgItemTextW(h, 103,
                            data->move
                                ? tr(L"创建后将当前应用移入该分类", L"Move this app to the new category")
                                : tr(L"分类名称（最多 16 个字符）", L"Name (up to 16 characters)"));
            SetDlgItemTextW(h, IDOK, data->creating ? tr(L"创建", L"Create") : tr(L"保存", L"Save"));
            SetDlgItemTextW(h, IDCANCEL, tr(L"取消", L"Cancel"));
            SendDlgItemMessageW(h, 102, EM_SETLIMITTEXT, 16, 0);
            if (!data->creating)
                SetDlgItemTextW(h, 102, data->model.labelFor(data->group).c_str());
            SendDlgItemMessageW(h, 102, EM_SETSEL, 0, -1);
            return TRUE;
        }
        if (msg == WM_CLOSE || (msg == WM_COMMAND && LOWORD(w) == IDCANCEL)) {
            EndDialog(h, IDCANCEL);
            return TRUE;
        }
        if (data && msg == WM_COMMAND && LOWORD(w) == IDOK) {
            wchar_t name[32] = {};
            GetDlgItemTextW(h, 102, name, 32);
            auto err = data->model.nameGroup(data->group, name, data->move);
            if (err) {
                auto hint =
                    err == ERROR_ALREADY_EXISTS
                        ? tr(L"分类名称已存在，请换个名字。", L"This name is already in use.")
                    : err == ERROR_INVALID_NAME
                        ? tr(L"请输入有效的分类名称。", L"Enter a valid category name.")
                        : tr(L"未能保存，请检查本地偏好文件。", L"Cannot save. Check local preferences.");
                SetDlgItemTextW(h, 104, hint);
                SetFocus(GetDlgItem(h, 102));
                return TRUE;
            }
            EndDialog(h, IDOK);
            return TRUE;
        }
        return FALSE;
    }
};
inline void appendGroupMenu(HMENU menu, const Model& model, int baseId, int current = -1) {
    int count = 0;
    for (int k = 0; k < CategoryCount; ++k) {
        if (!model.validGroup(k))
            continue;
        if (k == BuiltinCount)
            AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        UINT flags = MF_STRING | (k == current ? MF_CHECKED : 0);
        if (count > 0 && count % 16 == 0)
            flags |= MF_MENUBARBREAK;
        AppendMenuW(menu, flags, baseId + k, menuLabel(model.labelFor(k)).c_str());
        ++count;
    }
}
} // namespace st
