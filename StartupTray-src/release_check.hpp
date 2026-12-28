#pragma once
#include "startup.hpp"
#include <winhttp.h>
namespace st {
// Read only version numbers. Never use remote text for a URL, a command, or UI markup.
struct Version {
    std::array<int, 4> parts{};
    // Keep the three MSI version components independent of prerelease ordering.
    static constexpr int candidate = 65536, stable = 2 * candidate;
    bool valid() const { return parts[3] != 0; }
    static Version parse(std::string tag) {
        if (tag.size() > 48)
            return {};
        while (!tag.empty() && (tag.back() == '\n' || tag.back() == '\r'))
            tag.pop_back();
        size_t pos = 0;
        if (tag.empty())
            return {};
        if (tag[pos] == 'v')
            ++pos;
        Version v;
        auto number = [&](int& out) {
            auto start = pos;
            while (pos < tag.size() && tag[pos] >= '0' && tag[pos] <= '9') {
                out = out * 10 + (tag[pos++] - '0');
                if (out >= candidate || pos - start > 5)
                    return false;
            }
            return pos > start && (pos == start + 1 || tag[start] != '0');
        };
        for (int i = 0; i < 3; ++i) {
            if (i && (pos >= tag.size() || tag[pos++] != '.'))
                return {};
            if (!number(v.parts[i]))
                return {};
        }
        if (pos == tag.size())
            v.parts[3] = stable;
        else {
            const bool rc = tag.compare(pos, 4, "-rc.") == 0;
            if (!rc && tag.compare(pos, 6, "-beta."))
                return {};
            pos += rc ? 4 : 6;
            if (!number(v.parts[3]) || pos != tag.size() || !v.parts[3])
                return {};
            if (rc)
                v.parts[3] += candidate;
        }
        return v;
    }
    Str label() const {
        Str s = to_wstring(parts[0]) + L"." + to_wstring(parts[1]) + L"." + to_wstring(parts[2]);
        if (parts[3] > candidate && parts[3] < stable)
            s += L" RC " + to_wstring(parts[3] - candidate);
        else if (parts[3] < candidate)
            s += L" Beta " + to_wstring(parts[3]);
        return s;
    }
    static Version release(const std::string& json) {
        // GitHub's top-level tag_name is an unescaped ASCII version.
        int depth = 0;
        for (size_t i = 0; i < json.size(); ++i) {
            char c = json[i];
            if (c == '{' || c == '[')
                ++depth;
            else if (c == '}' || c == ']')
                --depth;
            else if (c == '"') {
                size_t start = ++i;
                while (i < json.size() && json[i] != '"') {
                    if (json[i] == '\\')
                        ++i;
                    ++i;
                }
                if (i >= json.size())
                    return {};
                if (depth != 1 || json.compare(start, i - start, "tag_name"))
                    continue;
                auto p = json.find_first_not_of(" \t\n\r", i + 1);
                if (p == std::string::npos || json[p] != ':')
                    continue;
                p = json.find_first_not_of(" \t\n\r", p + 1);
                if (p == std::string::npos || json[p] != '"')
                    return {};
                auto end = json.find('"', p + 1);
                if (end == std::string::npos)
                    return {};
                auto result = parse(json.substr(p + 1, end - p - 1));
                return result.parts[3] == stable ? result : Version{};
            }
        }
        return {};
    }
};
struct UpdateCheck {
    struct Http {
        HMODULE lib = LoadLibraryExW(L"winhttp.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
#define ST_HTTP(name)                                                                                        \
    decltype(&WinHttp##name) name = systemExport<decltype(&WinHttp##name)>(lib, "WinHttp" #name)
        ST_HTTP(Open);
        ST_HTTP(CloseHandle);
        ST_HTTP(SetTimeouts);
        ST_HTTP(Connect);
        ST_HTTP(OpenRequest);
        ST_HTTP(SetOption);
        ST_HTTP(SendRequest);
        ST_HTTP(ReceiveResponse);
        ST_HTTP(QueryHeaders);
        ST_HTTP(ReadData);
#undef ST_HTTP
        DWORD fetch(const wchar_t* host, const wchar_t* route, std::string& data,
                    size_t limit = 262144) const {
            data.clear();
            if (!Open || !CloseHandle || !SetTimeouts || !Connect || !OpenRequest || !SetOption ||
                !SendRequest || !ReceiveResponse || !QueryHeaders || !ReadData)
                return 0;
            struct Internet {
                HINTERNET h;
                decltype(&WinHttpCloseHandle) close;
                ~Internet() {
                    if (h)
                        close(h);
                }
            };
            Internet session{
                Open(L"StartupTray/0.9.13", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0),
                CloseHandle};
            if (!session.h || !SetTimeouts(session.h, 2000, 3000, 3000, 4000))
                return 0;
            Internet site{Connect(session.h, host, INTERNET_DEFAULT_HTTPS_PORT, 0), CloseHandle};
            if (!site.h)
                return 0;
            Internet request{
                OpenRequest(site.h, L"GET", route, nullptr, nullptr, nullptr, WINHTTP_FLAG_SECURE),
                CloseHandle};
            DWORD opt = WINHTTP_DISABLE_REDIRECTS | WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION;
            if (!request.h || !SetOption(request.h, WINHTTP_OPTION_DISABLE_FEATURE, &opt, sizeof(opt)) ||
                !SendRequest(request.h, nullptr, 0, nullptr, 0, 0, 0) || !ReceiveResponse(request.h, nullptr))
                return 0;
            DWORD status = 0, size = sizeof(status);
            if (!QueryHeaders(request.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr,
                              &status, &size, nullptr))
                return 0;
            if (status != 200)
                return status;
            char buf[4096];
            auto start = GetTickCount64();
            while (GetTickCount64() - start < (limit > 262144 ? 30000 : 6000)) {
                DWORD n = 0;
                if (!ReadData(request.h, buf, sizeof(buf), &n) || data.size() + n > limit)
                    return 0;
                if (!n)
                    return 200;
                data.append(buf, n);
            }
            return 0;
        }
    };
    struct Result {
        Version latest;
        bool complete = false;
        bool stablePage = false;
        void compare(DWORD code, const std::string& json, DWORD manifest, const std::string& tag) {
            Version stable = code == 200 ? Version::release(json) : Version{};
            Version preview = manifest == 200 ? Version::parse(tag) : Version{};
            stablePage = stable.valid() && stable.parts >= preview.parts;
            latest = stablePage ? stable : preview;
            complete = (code == 404 || stable.valid()) && preview.valid();
        }
    };
    static constexpr UINT_PTR timer = 715;
    HANDLE handle = nullptr;
    ULONGLONG started = 0;
    using State = std::shared_ptr<Result>;
    State state;
    UpdateCheck() = default;
    UpdateCheck(const UpdateCheck&) = delete;
    static DWORD WINAPI run(void* data) {
        std::unique_ptr<State> holder(static_cast<State*>(data));
        try {
            static const Http api;
            std::string json, tag;
            DWORD a = api.fetch(L"api.github.com", L"/repos/Martinlee-123/StartupTray/releases/latest", json);
            DWORD b = api.fetch(L"raw.githubusercontent.com",
                                L"/Martinlee-123/StartupTray/main/downloads/candidate.txt", tag);
            (*holder)->compare(a, json, b, tag);
        } catch (...) {
        }
        return 0;
    }
    bool start(LPTHREAD_START_ROUTINE task = run, State input = {}) {
        if (handle)
            return false;
        state = input ? std::move(input) : std::make_shared<Result>();
        auto transfer = new State(state);
        started = GetTickCount64();
        handle = CreateThread(nullptr, 0, task, transfer, 0, nullptr);
        if (!handle) {
            delete transfer;
            state.reset();
        }
        return handle != nullptr;
    }
    void close() {
        if (handle)
            CloseHandle(handle);
        handle = nullptr;
        state.reset();
    }
    ~UpdateCheck() { close(); }
};
} // namespace st
