#pragma once
#include "release_check.hpp"
#include <msi.h>
#include <msiquery.h>
#include <wintrust.h>
#include <softpub.h>

namespace st {
// A download is never an instruction. Construct the only allowed filename locally.
// SHA-256 checks data integrity. Authenticode and an exact leaf match establish trust.
struct Installer : UpdateCheck::Result {
    enum Status { Network, Corrupt, Untrusted, WrongProduct, NotInstalled, Ready };
    Status status = Network;
    static constexpr DWORD limit = 12 * 1024 * 1024;
    static Version current() { return Version::parse("v0.9.13-rc.2"); }
    static Str product(const Version& v) {
        return to_wstring(v.parts[0]) + L"." + to_wstring(v.parts[1]) + L"." + to_wstring(v.parts[2]);
    }
    static Str filename(const Version& v) {
        if (!v.valid() || v.parts[0] > 255 || v.parts[1] > 255)
            return {};
        Str s = v.label();
        const auto pos = s.find(L' ');
        if (pos != Str::npos) {
            s[pos] = L'-';
            s.erase(s.rfind(L' '), 1);
        }
        return L"StartupTray-v" + s + L"-Setup-x64.msi";
    }
    static bool upgrade(const Version& v) {
        return !filename(v).empty() && v.parts > current().parts && product(v) != product(current());
    }
    static Str expected(const std::string& text, const Str& name) {
        if (name.empty())
            return {};
        std::string suffix(name.begin(), name.end());
        Str result;
        for (size_t start = 0; start < text.size();) {
            auto end = text.find('\n', start);
            if (end == std::string::npos)
                end = text.size();
            auto line = text.substr(start, end - start);
            start = end + 1;
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            if (line.size() < 67 || line.substr(64, 2) != "  " ||
                line.find_first_not_of("0123456789abcdef") != 64)
                return {};
            if (line.compare(66, std::string::npos, suffix) == 0) {
                if (!result.empty())
                    return {};
                result.assign(line.begin(), line.begin() + 64);
            }
        }
        return result;
    }
    static Str sha(const void* bytes, DWORD size) {
        Digest digest{};
        if (!bytes || !size ||
            BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, (PUCHAR)bytes, size, digest.data(),
                       DWORD(digest.size())) < 0)
            return {};
        return digestName(digest);
    }
    static Str signer(const Str& fileName) {
        static const HMODULE lib = LoadLibraryExW(L"wintrust.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        auto verify = systemExport<decltype(&WinVerifyTrust)>(lib, "WinVerifyTrust");
        auto data =
            systemExport<decltype(&WTHelperProvDataFromStateData)>(lib, "WTHelperProvDataFromStateData");
        auto leaf =
            systemExport<decltype(&WTHelperGetProvSignerFromChain)>(lib, "WTHelperGetProvSignerFromChain");
        if (!verify || !data || !leaf || fileName.empty())
            return {};
        WINTRUST_FILE_INFO file{};
        file.cbStruct = sizeof(file);
        file.pcwszFilePath = fileName.c_str();
        WINTRUST_DATA trust{};
        trust.cbStruct = sizeof(trust);
        trust.dwUIChoice = WTD_UI_NONE;
        trust.fdwRevocationChecks = WTD_REVOKE_WHOLECHAIN;
        trust.dwProvFlags = WTD_REVOCATION_CHECK_CHAIN_EXCLUDE_ROOT;
        trust.dwUnionChoice = WTD_CHOICE_FILE;
        trust.pFile = &file;
        trust.dwStateAction = WTD_STATEACTION_VERIFY;
        GUID policy = WINTRUST_ACTION_GENERIC_VERIFY_V2;
        Str result;
        if (verify(HWND(INVALID_HANDLE_VALUE), &policy, &trust) == ERROR_SUCCESS) {
            auto provider = data(trust.hWVTStateData);
            auto cert = provider ? leaf(provider, 0, FALSE, 0) : nullptr;
            if (cert && cert->csCertChain && cert->pasCertChain) {
                auto ctx = cert->pasCertChain[0].pCert;
                if (ctx)
                    result = sha(ctx->pbCertEncoded, ctx->cbCertEncoded);
            }
        }
        trust.dwStateAction = WTD_STATEACTION_CLOSE;
        verify(HWND(INVALID_HANDLE_VALUE), &policy, &trust);
        return result;
    }
    static bool matches(const Str& file, const Version& v) {
        static const HMODULE dll = LoadLibraryExW(L"msi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
#define ST_MSI(name) auto name = systemExport<decltype(&Msi##name)>(dll, "Msi" #name)
        ST_MSI(OpenDatabaseW);
        ST_MSI(DatabaseOpenViewW);
        ST_MSI(ViewExecute);
        ST_MSI(ViewFetch);
        ST_MSI(RecordGetStringW);
        ST_MSI(CloseHandle);
#undef ST_MSI
        if (!OpenDatabaseW || !DatabaseOpenViewW || !ViewExecute || !ViewFetch || !RecordGetStringW ||
            !CloseHandle)
            return false;
        MSIHANDLE db = 0;
        if (OpenDatabaseW(file.c_str(), nullptr, &db) != ERROR_SUCCESS)
            return false;
        auto property = [&](const wchar_t* key, const Str& wanted) {
            Str query = Str(L"SELECT `Value` FROM `Property` WHERE `Property`='") + key + L"'";
            MSIHANDLE view = 0, row = 0;
            wchar_t val[256]{};
            DWORD size = 256;
            bool result = DatabaseOpenViewW(db, query.c_str(), &view) == ERROR_SUCCESS &&
                          ViewExecute(view, 0) == ERROR_SUCCESS && ViewFetch(view, &row) == ERROR_SUCCESS &&
                          RecordGetStringW(row, 1, val, &size) == ERROR_SUCCESS && wanted == val;
            if (row)
                CloseHandle(row);
            if (view)
                CloseHandle(view);
            return result;
        };
        bool match = property(L"UpgradeCode", L"{9A58499E-C86F-4BF7-953B-632708E9421B}") &&
                     property(L"ProductVersion", product(v)) &&
                     property(L"ProductName", L"StartupTray " + v.label() + L" (x64)");
        CloseHandle(db);
        return match;
    }
    static bool installed() {
        Str dir = shellPath(FOLDERID_LocalAppData);
        Str path = dir + L"\\Programs\\StartupTray\\StartupTray.exe";
        wchar_t location[512]{};
        DWORD bytes = sizeof(location);
        return !dir.empty() && !_wcsicmp(path.c_str(), exePath().c_str()) &&
               RegGetValueW(HKEY_CURRENT_USER, L"Software\\StartupTray\\Installer", L"Location",
                            RRF_RT_REG_SZ, nullptr, location, &bytes) == ERROR_SUCCESS &&
               !_wcsicmp(path.c_str(),
                         (Str(location) +
                          ((*location && location[wcslen(location) - 1] == L'\\') ? L"" : L"\\") +
                          L"StartupTray.exe")
                             .c_str());
    }
    explicit Installer(Version v) { latest = v; }
    Installer(const Installer&) = delete;
    ~Installer() {
        if (lock != INVALID_HANDLE_VALUE)
            CloseHandle(lock);
        if (!staged.empty() && !handedOff)
            DeleteFileW(staged.c_str());
    }
    static bool sameSigner(const Str& a, const Str& b) { return a.size() == 64 && a == b; }
    void fetch() {
        auto name = filename(latest);
        if (name.empty()) {
            status = WrongProduct;
            return;
        }
        UpdateCheck::Http http;
        auto get = [&](const Str& leaf, std::string& data, size_t cap) {
            const Str path = L"/Martinlee-123/StartupTray/main/downloads/" + leaf;
            return http.fetch(L"raw.githubusercontent.com", path.c_str(), data, cap) == 200;
        };
        std::string sum, bytes;
        if (!get(L"SHA256SUMS.txt", sum, 262144))
            return;
        Str hash = expected(sum, name);
        if (hash.empty()) {
            status = Corrupt;
            return;
        }
        if (get(name, bytes, limit))
            inspect(bytes, hash);
    }
    static DWORD WINAPI run(void* arg) {
        std::unique_ptr<UpdateCheck::State> job(static_cast<UpdateCheck::State*>(arg));
        try {
            static_cast<Installer&>(**job).fetch();
        } catch (...) {
        }
        return 0;
    }
    void inspect(const std::string& bytes, const Str& hash) {
        status = Corrupt;
        if (!staged.empty() || bytes.empty() || bytes.size() > limit || hash.size() != 64 ||
            sha(bytes.data(), DWORD(bytes.size())) != hash)
            return;
        wchar_t temp[MAX_PATH]{}, id[40]{};
        GUID guid{};
        auto n = GetTempPathW(MAX_PATH, temp);
        if (!n || n >= MAX_PATH || GetDriveTypeW(Str(temp, 3).c_str()) != DRIVE_FIXED ||
            CoCreateGuid(&guid) != S_OK || !StringFromGUID2(guid, id, 40))
            return;
        Str path = Str(temp) + L"StartupTray-" + id + L".msi";
        if (path.size() >= MAX_PATH)
            return;
        HANDLE out =
            CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (out == INVALID_HANDLE_VALUE)
            return;
        staged = path;
        DWORD wrote = 0;
        bool ok = WriteFile(out, bytes.data(), DWORD(bytes.size()), &wrote, nullptr) &&
                  wrote == bytes.size() && FlushFileBuffers(out);
        CloseHandle(out);
        if (!ok)
            return;
        lock = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                           FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        BY_HANDLE_FILE_INFORMATION info{};
        if (lock == INVALID_HANDLE_VALUE || !GetFileInformationByHandle(lock, &info) ||
            (info.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)) ||
            info.nFileSizeHigh || info.nFileSizeLow != bytes.size() || info.nNumberOfLinks != 1)
            return;
        std::string check(bytes.size(), '\0');
        DWORD count = 0;
        if (!ReadFile(lock, check.data(), DWORD(check.size()), &count, nullptr) || count != bytes.size() ||
            check != bytes)
            return;
        status = Untrusted;
        Str msiSigner = signer(path), localSigner = signer(exePath());
        if (!sameSigner(localSigner, msiSigner))
            return;
        status = WrongProduct;
        if (!upgrade(latest) || !matches(path, latest))
            return;
        status = installed() ? Ready : NotInstalled;
    }
    bool launch() {
        if (status != Ready || handedOff || lock == INVALID_HANDLE_VALUE || !installed() || !upgrade(latest))
            return false;
        wchar_t dir[MAX_PATH]{};
        auto len = GetSystemDirectoryW(dir, MAX_PATH);
        if (!len || len >= MAX_PATH)
            return false;
        const Str exe = Str(dir) + L"\\msiexec.exe";
        Str cmd = L"\"" + exe + L"\" /i \"" + staged + L"\" /norestart";
        // Keep the read lock in the child until Windows Installer has consumed the file.
        SIZE_T size = 0;
        InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
        if (!size || size > 65536)
            return false;
        std::vector<BYTE> buf(size);
        STARTUPINFOEXW si{};
        si.StartupInfo.cb = sizeof(si);
        si.lpAttributeList = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(buf.data());
        if (!InitializeProcThreadAttributeList(si.lpAttributeList, 1, 0, &size))
            return false;
        PROCESS_INFORMATION pi{};
        bool ok = SetHandleInformation(lock, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT) &&
                  UpdateProcThreadAttribute(si.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, &lock,
                                            sizeof(lock), nullptr, nullptr) &&
                  CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, TRUE,
                                 EXTENDED_STARTUPINFO_PRESENT, nullptr, dir, &si.StartupInfo, &pi);
        SetHandleInformation(lock, HANDLE_FLAG_INHERIT, 0);
        DeleteProcThreadAttributeList(si.lpAttributeList);
        if (!ok)
            return false;
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        handedOff = true;
        return true;
    }

  private:
    HANDLE lock = INVALID_HANDLE_VALUE;
    Str staged;
    bool handedOff = false;
};
} // namespace st
