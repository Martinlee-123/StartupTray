#pragma once
#include "model.hpp"

namespace st {
// A demonstration opens in its own process. Never use local startup paths or real app commands.
inline void sampleApps(Model& model) {
    model = Model{};
    model.demo = true;
    model.sampleSession = true;
    auto add = [&](const wchar_t* name, bool enabled) {
        Str id = name;
        model.db.entries.push_back(
            {User, id, L"C:\\Demo\\" + id + L".exe", id, L"", enabled ? Approval{} : Approval{}.flip()});
    };
    add(L"OneDrive", true);
    add(L"Steam", false);
    add(L"Discord", true);
    add(L"Spotify", false);
    add(L"Word", false);
    add(L"Excel", true);
    add(L"PowerPoint", false);
    add(L"OneNote", true);
    add(L"WeChat", true);
    add(L"Zoom", true);
    add(L"Dropbox", false);
    add(L"Google Chrome", false);
    add(L"ChatGPT", true);
    add(L"Notion", false);
    add(L"Example Notes", true);
    add(L"SecurityHealth", true);
    model.pins.initial(model.db);
}
} // namespace st
