#pragma once
#include "startup.hpp"

namespace st {
// SHGetKnownFolderPath loads shell components that stay mapped for the lifetime of
// the process. Query the three Windows-managed paths in a short-lived copy on
// silent startup only. No disk cache, guesses about folder locations or background service.
struct FolderProbe {
    static constexpr const wchar_t* option = L"--query-tray-folders";
    struct Packet {
        wchar_t paths[3][512];
    };
    static_assert(sizeof(Packet) < 4096);
    struct Handle {
        HANDLE h = nullptr;
        Handle() = default;
        Handle(const Handle&) = delete;
        ~Handle() {
            if (h)
                CloseHandle(h);
        }
    };
    static int send() {
        HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
        if (GetFileType(output) != FILE_TYPE_PIPE)
            return 1;
        Packet data{};
        for (size_t i = 0; i < std::size(startupIds); ++i) {
            Str path = shellPath(*startupIds[i]);
            if (path.empty() || path.size() >= std::size(data.paths[i]))
                return 2;
            wcscpy_s(data.paths[i], path.c_str());
        }
        DWORD n = 0;
        return WriteFile(output, &data, sizeof(data), &n, nullptr) && n == sizeof(data) ? 0 : 3;
    }
    static bool accept(const Packet& data) {
        std::array<Str, 3> resolved;
        for (size_t i = 0; i < resolved.size(); ++i) {
            const auto& p = data.paths[i];
            if (!p[0] || p[std::size(p) - 1] || (p[1] != L':' && !(p[0] == L'\\' && p[1] == L'\\')))
                return false;
            resolved[i] = p;
        }
        startupPaths = std::move(resolved);
        return true;
    }
    static bool load() {
        startupPaths = {};
        Handle in, out;
        SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
        if (!CreatePipe(&in.h, &out.h, &sa, 4096) || !SetHandleInformation(in.h, HANDLE_FLAG_INHERIT, 0))
            return false;
        SIZE_T length = 0;
        InitializeProcThreadAttributeList(nullptr, 1, 0, &length);
        if (!length || length > 65536)
            return false;
        std::vector<BYTE> buffer(length);
        STARTUPINFOEXW si{};
        si.StartupInfo.cb = sizeof(si);
        si.StartupInfo.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
        si.StartupInfo.wShowWindow = SW_HIDE;
        si.StartupInfo.hStdOutput = out.h;
        si.lpAttributeList = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(buffer.data());
        if (!InitializeProcThreadAttributeList(si.lpAttributeList, 1, 0, &length))
            return false;
        PROCESS_INFORMATION pi{};
        const Str path = exePath();
        Str command = L"\"" + path + L"\" " + option;
        bool ok = !path.empty() &&
                  UpdateProcThreadAttribute(si.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, &out.h,
                                            sizeof(out.h), nullptr, nullptr) &&
                  CreateProcessW(path.c_str(), command.data(), nullptr, nullptr, TRUE,
                                 CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT, nullptr, nullptr,
                                 &si.StartupInfo, &pi);
        DeleteProcThreadAttributeList(si.lpAttributeList);
        if (!ok)
            return false;
        CloseHandle(pi.hThread);
        Handle process;
        process.h = pi.hProcess;
        Packet data{};
        // The packet is the commit point. Some environments spend a second
        // tearing the child down after its write. Do not hold up the tray for that.
        DWORD available = 0, got = 0;
        const auto start = GetTickCount64();
        do {
            if (!PeekNamedPipe(in.h, nullptr, 0, nullptr, &available, nullptr))
                break;
            if (available == sizeof(data))
                return ReadFile(in.h, &data, sizeof(data), &got, nullptr) && got == sizeof(data) &&
                       accept(data);
            if (WaitForSingleObject(process.h, 4) == WAIT_OBJECT_0 && !available) {
                if (!PeekNamedPipe(in.h, nullptr, 0, nullptr, &available, nullptr) || !available)
                    break;
            }
        } while (GetTickCount64() - start < 250);
        return false;
    }
};
} // namespace st
