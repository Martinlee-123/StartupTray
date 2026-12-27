#pragma once
#include "startup.hpp"

namespace st {
// Last-chance diagnostics only. Do not collect command lines, module paths, or memory dumps.
// Keep the handler independent of UI, COM, heap allocation and the normal application logs.
struct CrashLog {
    static constexpr DWORD limit = 16 * 1024;
    static constexpr char header[] = "StartupTray crash log v1\r\n";
    static inline Str path;
    static inline volatile LONG writing = 0;
    static inline LPTOP_LEVEL_EXCEPTION_FILTER previous = nullptr;

    static bool writeAll(HANDLE h, const char* text, DWORD size) noexcept {
        DWORD wrote = 0;
        return WriteFile(h, text, size, &wrote, nullptr) && wrote == size;
    }
    static void digits(char* out, DWORD value, int width, int base = 10) noexcept {
        while (width) {
            out[--width] = "0123456789ABCDEF"[value % base];
            value /= base;
        }
    }
    static bool append(HANDLE file, DWORD code) noexcept {
        BY_HANDLE_FILE_INFORMATION data{};
        if (GetFileType(file) != FILE_TYPE_DISK || !GetFileInformationByHandle(file, &data) ||
            data.nNumberOfLinks != 1 || data.nFileSizeHigh || data.nFileSizeLow > limit ||
            (data.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)))
            return false;
        constexpr DWORD prefix = sizeof(header) - 1;
        DWORD size = data.nFileSizeLow;
        if (size) {
            char marker[prefix];
            DWORD read = 0;
            if (!ReadFile(file, marker, prefix, &read, nullptr) || read != prefix ||
                std::memcmp(header, marker, prefix))
                return false;
        } else if (!writeAll(file, header, prefix))
            return false;

        SYSTEMTIME utc{};
        GetSystemTime(&utc);
        char line[] = "0000-00-00T00:00:00Z 0.9.11.10 SEH 0x00000000\r\n";
        digits(line, utc.wYear, 4);
        digits(line + 5, utc.wMonth, 2);
        digits(line + 8, utc.wDay, 2);
        digits(line + 11, utc.wHour, 2);
        digits(line + 14, utc.wMinute, 2);
        digits(line + 17, utc.wSecond, 2);
        digits(line + sizeof(line) - 11, code, 8, 16);
        constexpr DWORD len = sizeof(line) - 1;
        // The file pointer is just past the verified header. Reuse the space when full.
        if (size + len > limit) {
            if (!SetEndOfFile(file))
                return false;
        } else if (SetFilePointer(file, 0, nullptr, FILE_END) == INVALID_SET_FILE_POINTER)
            return false;
        return writeAll(file, line, len);
    }
    static bool record(const wchar_t* name, DWORD code) noexcept {
        HANDLE file = CreateFileW(name, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, nullptr, OPEN_ALWAYS,
                                  FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        if (file == INVALID_HANDLE_VALUE)
            return false;
        bool ok = append(file, code);
        CloseHandle(file);
        return ok;
    }
    static LONG WINAPI handle(EXCEPTION_POINTERS* exception) noexcept {
        if (InterlockedCompareExchange(&writing, 1, 0))
            return EXCEPTION_CONTINUE_SEARCH;
        if (exception && exception->ExceptionRecord)
            record(path.c_str(), exception->ExceptionRecord->ExceptionCode);
        InterlockedExchange(&writing, 0);
        return previous ? previous(exception) : EXCEPTION_CONTINUE_SEARCH;
    }
    static void install() {
        Str base = known(FOLDERID_LocalAppData);
        if (!local(base))
            return;
        Str dir = base + L"\\StartupTray";
        if (!CreateDirectoryW(dir.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
            return;
        DWORD attrs = GetFileAttributesW(dir.c_str());
        if (attrs == INVALID_FILE_ATTRIBUTES || !(attrs & FILE_ATTRIBUTE_DIRECTORY) ||
            (attrs & FILE_ATTRIBUTE_REPARSE_POINT))
            return;
        path = dir + L"\\crash-v1.log";
        previous = SetUnhandledExceptionFilter(handle);
    }
};
} // namespace st
