#pragma once
#include "timeline.hpp"
#include <tlhelp32.h>
#include <psapi.h>
#include <wintrust.h>
#include <softpub.h>

namespace st {
inline Str signatureLabel(const Entry& e, bool demo) {
    if (demo)
        return tr(L"示例，未验证签名", L"Sample, not checked");
    auto path = appPath(e);
    if (healthOf(e, false) != Health::Present)
        return tr(L"无法核实", L"Unavailable");
    static const HMODULE trustLib = LoadLibraryExW(L"wintrust.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    const auto verify = systemExport<decltype(&WinVerifyTrust)>(trustLib, "WinVerifyTrust");
    const auto providerFor =
        systemExport<decltype(&WTHelperProvDataFromStateData)>(trustLib, "WTHelperProvDataFromStateData");
    const auto signerFor =
        systemExport<decltype(&WTHelperGetProvSignerFromChain)>(trustLib, "WTHelperGetProvSignerFromChain");
    if (!verify)
        return tr(L"无法调用本机签名服务", L"Local signature service unavailable");
    WINTRUST_FILE_INFO file{};
    file.cbStruct = sizeof(file);
    file.pcwszFilePath = path.c_str();
    WINTRUST_DATA trust{};
    trust.cbStruct = sizeof(trust);
    trust.dwUIChoice = WTD_UI_NONE;
    trust.fdwRevocationChecks = WTD_REVOKE_NONE;
    trust.dwUnionChoice = WTD_CHOICE_FILE;
    trust.pFile = &file;
    trust.dwStateAction = WTD_STATEACTION_VERIFY;
    trust.dwProvFlags = WTD_CACHE_ONLY_URL_RETRIEVAL | WTD_REVOCATION_CHECK_NONE;
    GUID policy = WINTRUST_ACTION_GENERIC_VERIFY_V2;
    auto rc = verify(HWND(INVALID_HANDLE_VALUE), &policy, &trust);
    Str result;
    if (rc == ERROR_SUCCESS) {
        result = tr(L"本机验证通过（未联网查吊销）", L"Verified locally, no revocation check");
        auto provider = providerFor ? providerFor(trust.hWVTStateData) : nullptr;
        auto signer = provider && signerFor ? signerFor(provider, 0, FALSE, 0) : nullptr;
        if (signer && signer->csCertChain && signer->pasCertChain && signer->pasCertChain[0].pCert) {
            wchar_t publisher[384]{};
            static const auto readName =
                systemExport<decltype(&CertGetNameStringW)>(cryptLibrary(), "CertGetNameStringW");
            if (readName && readName(signer->pasCertChain[0].pCert, CERT_NAME_SIMPLE_DISPLAY_TYPE, 0, nullptr,
                                     publisher, 384) > 1)
                result += L"\n      " + clean(publisher).substr(0, 180);
        }
    } else if (rc == TRUST_E_NOSIGNATURE)
        result = tr(L"未找到嵌入签名", L"No embedded signature found");
    else {
        wchar_t code[16]{};
        swprintf_s(code, L"0x%08lX", DWORD(rc));
        result = tr(L"离线未能验证  ", L"Offline verification failed  ") + Str(code);
    }
    trust.dwStateAction = WTD_STATEACTION_CLOSE;
    verify(HWND(INVALID_HANDLE_VALUE), &policy, &trust);
    return result;
}
struct Usage {
    ULONGLONG cpu = 0, ram = 0;
    int count = 0, tenths = -1;
    // CPU time and elapsed time are expressed in the same 100 ns unit.
    static int usageRate(ULONGLONG cpuDelta, ULONGLONG wall, DWORD cores) {
        if (!wall || !cores)
            return -1;
        return int(std::min(1000.0, double(cpuDelta) * 1000.0 / wall / cores) + 0.5);
    }
    Str describe() const {
        if (!count)
            return tr(L"没有匹配到可读取的进程", L"No matching readable process");
        return to_wstring(count) + tr(L" 个进程   ·   CPU ", L" processes   ·   CPU ") +
               to_wstring(cpu / 10000) + L" ms" +
               (tenths < 0 ? Str()
                           : L"  (" + to_wstring(tenths / 10) + L"." + to_wstring(tenths % 10) + L"%)") +
               L"   ·   " + to_wstring(ram / 1048576) + L" MiB";
    }
};
struct Audit {
    std::map<Str, int> targets;
    std::map<Str, Usage> samples;
    struct ProcessPoint {
        Str path;
        ULONGLONG created, cpu;
    };
    std::map<DWORD, ProcessPoint> previous;
    ULONGLONG previousTick = 0;
    FILETIME sampled{};
    bool loginSample = false;
    int duplicateCount = 0;
    void group(const Inventory& db) {
        targets.clear();
        duplicateCount = 0;
        for (auto& e : db.entries) {
            auto p = lower(appPath(e));
            if (extension(p) == L".exe" && p.size() > 3 && p[1] == L':' && ++targets[p] == 2)
                ++duplicateCount;
        }
    }
    int copies(const Entry& e) const {
        auto n = targets.find(lower(appPath(e)));
        return n == targets.end() ? 0 : n->second;
    }
    // Single observation, on demand or one minute into a tray sign-in.
    // Only aggregate exact-path matches from the current Windows session.
    bool sample(const Inventory& db, bool demo, ULONGLONG since = 0) {
        group(db);
        samples.clear();
        sampled = {};
        loginSample = since != 0;
        if (demo) {
            previous.clear();
            previousTick = 0;
            int i = 0;
            for (auto& pair : targets) {
                if (base(pair.first) == L"example notes.exe")
                    continue;
                ++i;
                samples[pair.first] = {ULONGLONG(17 * i) * 10000, ULONGLONG(24 + i * 10) * 1048576, 1};
            }
        } else {
            HANDLE list = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
            if (list == INVALID_HANDLE_VALUE)
                return false;
            DWORD session = 0;
            PROCESSENTRY32W p{};
            p.dwSize = sizeof(p);
            if (!ProcessIdToSessionId(GetCurrentProcessId(), &session) || !Process32FirstW(list, &p)) {
                CloseHandle(list);
                return false;
            }
            std::map<DWORD, ProcessPoint> points;
            std::map<Str, ULONGLONG> deltas;
            std::set<Str> incomplete;
            const auto tick = GetTickCount64();
            std::set<Str> names;
            for (auto& pair : targets)
                names.insert(base(pair.first));
            do {
                if (!names.count(lower(p.szExeFile)))
                    continue;
                DWORD s = 0;
                if (!ProcessIdToSessionId(p.th32ProcessID, &s) || s != session)
                    continue;
                HANDLE proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, p.th32ProcessID);
                if (!proc)
                    continue;
                wchar_t file[32768];
                DWORD n = 32768;
                FILETIME a, b, k, u;
                PROCESS_MEMORY_COUNTERS memory{};
                memory.cb = sizeof(memory);
                if (QueryFullProcessImageNameW(proc, 0, file, &n) && GetProcessTimes(proc, &a, &b, &k, &u) &&
                    ticksOf(a) >= since && GetProcessMemoryInfo(proc, &memory, sizeof(memory))) {
                    auto id = lower(Str(file, n));
                    if (targets.count(id)) {
                        auto& x = samples[id];
                        ++x.count;
                        const auto cpu = ticksOf(k) + ticksOf(u);
                        x.cpu += cpu;
                        points.emplace(p.th32ProcessID, ProcessPoint{id, ticksOf(a), cpu});
                        auto old = previous.find(p.th32ProcessID);
                        if (old != previous.end() && old->second.created == ticksOf(a) &&
                            old->second.path == id && old->second.cpu <= cpu)
                            deltas[id] += cpu - old->second.cpu;
                        else
                            incomplete.insert(id);
                        x.ram += memory.WorkingSetSize;
                    }
                }
                CloseHandle(proc);
            } while (Process32NextW(list, &p));
            const bool complete = GetLastError() == ERROR_NO_MORE_FILES;
            CloseHandle(list);
            if (!complete) {
                samples.clear();
                return false;
            }
            for (const auto& [pid, before] : previous)
                if (!points.count(pid) || points.at(pid).created != before.created)
                    incomplete.insert(before.path);
            if (previousTick && tick > previousTick && tick - previousTick >= 250) {
                const DWORD cores = GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
                for (auto& [path, timer] : deltas)
                    if (!incomplete.count(path))
                        samples.at(path).tenths =
                            Usage::usageRate(timer, (tick - previousTick) * 10000, cores);
            }
            previous.swap(points);
            previousTick = tick;
        }
        sampled = nowUTC();
        return true;
    }
    Str impact(const Entry& e) const {
        if (!ticksOf(sampled))
            return tr(L"可在启动体检中采样", L"Sample in Health");
        auto it = samples.find(lower(appPath(e)));
        return (it == samples.end() ? Usage{} : it->second).describe();
    }
    Str advice(const Entry& e, bool demo) const {
        if (!e.state.known())
            return tr(L"状态无法确认，请先在 Windows 启动设置核对",
                      L"Check the unknown state in Windows Startup settings.");
        if (e.protectedItem() || !e.writable())
            return tr(L"保留当前设置，交由系统管理", L"Keep the current system settings");
        auto health = healthOf(e, demo);
        if (health == Health::Unverified)
            return tr(L"路径未核实，先查看文件位置与发布者",
                      L"Verify the file location and publisher first.");
        if (health == Health::Missing)
            return tr(L"请先确认是否已卸载，再考虑关闭", L"Confirm the app was removed before disabling");
        auto group = classify(e).group;
        if (group == System || group == Security || all(e.src))
            return tr(L"建议保留，先核实系统和安全依赖", L"Keep until system dependencies are checked");
        if (copies(e) > 1)
            return tr(L"同路径有多个入口，请逐项核对参数",
                      L"Multiple entries share this path. Compare their purposes.");
        if (!e.state.enabled())
            return tr(L"已关闭，无需调整", L"Already off");
        if (group == Play)
            return tr(L"可按需打开游戏客户端，关闭自启动可能推迟更新",
                      L"Launch on demand if game updates can wait.");
        if (group == Media || group == Browser)
            return tr(L"不需要后台通知或更新时可考虑关闭",
                      L"Consider disabling if background updates can wait");
        if (group == Cloud || group == Social)
            return tr(L"依赖消息或同步时建议保留", L"Keep for messaging or synchronization");
        return tr(L"暂时保留，确认用途后再决定", L"Keep until the purpose is clear");
    }
};
} // namespace st
