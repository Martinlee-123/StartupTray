#pragma once
#include "history.hpp"
namespace st {
inline AppIdentity readMetadata(const Str& path) {
    AppIdentity info;
    static HMODULE version = LoadLibraryExW(L"version.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    static const auto size =
        systemExport<decltype(&GetFileVersionInfoSizeW)>(version, "GetFileVersionInfoSizeW");
    static const auto get = systemExport<decltype(&GetFileVersionInfoW)>(version, "GetFileVersionInfoW");
    static const auto query = systemExport<decltype(&VerQueryValueW)>(version, "VerQueryValueW");
    if (!size || !get || !query)
        return info;
    DWORD dummy = 0, len = size(path.c_str(), &dummy);
    if (!len || len > 4194304)
        return info;
    vector<BYTE> bytes(len);
    if (!get(path.c_str(), 0, len, bytes.data()))
        return info;
    struct Lang {
        WORD language, codepage;
    };
    Lang* codes = nullptr;
    UINT n = 0;
    if (!query(bytes.data(), L"\\VarFileInfo\\Translation", (void**)&codes, &n))
        return info;
    auto read = [&](Str& target, const Lang& code, const wchar_t* field) {
        if (!target.empty())
            return;
        wchar_t key[100];
        swprintf_s(key, L"\\StringFileInfo\\%04x%04x\\%ls", code.language, code.codepage, field);
        wchar_t* s = nullptr;
        UINT count = 0;
        if (query(bytes.data(), key, (void**)&s, &count) && count > 1 && count <= 1024) {
            Str value(s, count - 1);
            if (value.find(L'\0') == Str::npos)
                target = clean(value);
        }
    };
    for (UINT k = 0; k < std::min<UINT>(8, n / sizeof(Lang)); ++k) {
        read(info.product, codes[k], L"ProductName");
        read(info.description, codes[k], L"FileDescription");
        read(info.vendor, codes[k], L"CompanyName");
        read(info.original, codes[k], L"OriginalFilename");
    }
    return info;
}
struct IdentityCache {
    struct Cached {
        Str stamp;
        AppIdentity info;
    };
    std::map<Str, Cached> files;
    struct Link {
        Str stamp, target;
        Bytes content;
    };
    std::map<Str, Link> links;
    // Only the pinned preview may reuse link targets. Full scans and writes resolve them live.
    // A warm Quick frame may validate the cache, but misses require the worker.
    bool populate(Inventory& db, const std::set<Str>* wanted = nullptr, bool preview = false,
                  bool cachedOnly = false) {
        if (files.size() > 1024)
            files.clear();
        for (auto& e : db.entries) {
            if (wanted && !wanted->count(e.id()))
                continue;
            auto& i = e.identity;
            Str target;
            if (folder(e.src)) {
                target = e.cmd;
                if (extension(e.cmd) == L".lnk" && local(e.cmd)) {
                    DWORD attrs = GetFileAttributesW(e.cmd.c_str());
                    if (attrs != INVALID_FILE_ATTRIBUTES &&
                        !(attrs & (FILE_ATTRIBUTE_OFFLINE | FILE_ATTRIBUTE_REPARSE_POINT))) {
                        Bytes content;
                        const bool cacheable =
                            preview && !e.stamp.empty() && bytesFromFile(e.cmd, content, 32768);
                        auto found = links.find(e.cmd);
                        if (cacheable && found != links.end() && found->second.stamp == e.stamp &&
                            found->second.content == content)
                            target = found->second.target;
                        else {
                            if (cachedOnly)
                                return false;
                            target = shortcutTarget(e.cmd);
                            if (cacheable && !target.empty() && target != e.cmd) {
                                if (links.size() >= 32)
                                    links.erase(links.begin());
                                links[e.cmd] = {e.stamp, target, std::move(content)};
                            }
                        }
                    }
                }
            } else
                target = executable(e.cmd);
            i.target = target;
            if (extension(target) != L".exe" || !local(target))
                continue;
            WIN32_FILE_ATTRIBUTE_DATA data{};
            if (!GetFileAttributesExW(target.c_str(), GetFileExInfoStandard, &data) ||
                (data.dwFileAttributes &
                 (FILE_ATTRIBUTE_OFFLINE | FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)))
                continue;
            auto& item = files[target];
            auto stamp = fileStamp(data);
            if (item.stamp != stamp) {
                if (cachedOnly)
                    return false;
                item.info = readMetadata(target);
                item.info.target = target;
                item.stamp = stamp;
            }
            i = item.info;
        }
        return true;
    }
};
} // namespace st
