#include <windows.h>
#include <psapi.h>
#include <iostream>
#include <filesystem>
#include <string>
#include <algorithm>
#include <map>
#include <vector>
struct Stats {
    size_t ws = 0, privateWs = 0, commit = 0;
    DWORD gdi = 0, user = 0;
    int samples = 0;
};
int wmain(int argc, wchar_t** argv) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    auto exe = std::filesystem::absolute(argv[0]).parent_path() / L"DeskIsland.exe";
    const bool snapshot = argc == 2 && !wcscmp(argv[1], L"--snapshot");
    const bool soak = argc == 2 && !wcscmp(argv[1], L"--soak");
    if (argc > 1 && !snapshot && !soak)
        return 10;
    auto cmd = L"\"" + exe.wstring() + L"\" --probe" +
               (snapshot ? L" --snapshot"
                : soak   ? L" --soak"
                         : L"");
    STARTUPINFO si{sizeof si};
    PROCESS_INFORMATION p{};
    HDESK desktop = nullptr;
    auto name = L"DeskIslandTest" + std::to_wstring(GetCurrentProcessId());
    if (soak || snapshot) {
        desktop = CreateDesktop(name.c_str(), nullptr, nullptr, 0, GENERIC_ALL, nullptr);
        if (!desktop)
            return 11;
        si.lpDesktop = name.data();
    }
    std::cout << std::unitbuf;
    auto job = CreateJobObject(nullptr, nullptr);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (!SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof limits))
        return 12;
    if (!CreateProcess(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, CREATE_SUSPENDED, nullptr, nullptr,
                       &si, &p))
        return 1;
    if (!AssignProcessToJobObject(job, p.hProcess)) {
        TerminateProcess(p.hProcess, 1);
        return 2;
    }
    auto start = GetTickCount64();
    ResumeThread(p.hThread);
    if (snapshot) {
        DWORD code = 1;
        if (WaitForSingleObject(p.hProcess, 15000) == WAIT_OBJECT_0)
            GetExitCodeProcess(p.hProcess, &code);
        CloseHandle(p.hProcess);
        CloseHandle(p.hThread);
        CloseHandle(job);
        CloseDesktop(desktop);
        return int(code);
    }
    std::cout << "pid " << p.dwProcessId << " screen " << GetSystemMetrics(SM_CXSCREEN) << "x"
              << GetSystemMetrics(SM_CYSCREEN) << " dpi " << GetDpiForSystem() << "\n";
    std::map<int, Stats> buckets;
    size_t peak = 0;
    int maxCount = 0;
    uint64_t idleStart = 0, idleTime = 0, idleEnd = 0, lastTime = 0;
    while (WaitForSingleObject(p.hProcess, 10) == WAIT_TIMEOUT) {
        auto elapsed = GetTickCount64() - start;
        int sec = int(elapsed / 1000);
        if (sec > (soak ? 28900 : 100)) {
            TerminateJobObject(job, 9);
            return 9;
        }
        alignas(8) BYTE buf[4096]{};
        auto list = reinterpret_cast<JOBOBJECT_BASIC_PROCESS_ID_LIST*>(buf);
        if (!QueryInformationJobObject(job, JobObjectBasicProcessIdList, list, sizeof buf, nullptr))
            return 4;
        maxCount = std::max(maxCount, int(list->NumberOfProcessIdsInList));
        size_t priv = 0, ws = 0, commit = 0;
        DWORD gdi = 0, user = 0;
        for (DWORD i = 0; i < list->NumberOfProcessIdsInList; i++) {
            auto h = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE,
                                 DWORD(list->ProcessIdList[i]));
            if (!h)
                continue;
            PROCESS_MEMORY_COUNTERS_EX2 mem{};
            mem.cb = sizeof mem;
            if (!GetProcessMemoryInfo(h, (PROCESS_MEMORY_COUNTERS*)&mem, sizeof mem))
                return 6;
            priv += mem.PrivateWorkingSetSize;
            ws += mem.WorkingSetSize;
            commit += mem.PrivateUsage;
            gdi += GetGuiResources(h, GR_GDIOBJECTS);
            user += GetGuiResources(h, GR_USEROBJECTS);
            CloseHandle(h);
        }
        auto& v = buckets[sec < 14 ? sec : 14 + (sec - 14) / 60];
        v.ws = std::max(v.ws, ws);
        v.privateWs = std::max(v.privateWs, priv);
        v.commit = std::max(v.commit, commit);
        v.gdi = std::max(v.gdi, gdi);
        v.user = std::max(v.user, user);
        v.samples++;
        peak = std::max(peak, priv);
        if (elapsed > 12000) {
            FILETIME a, b, k, u;
            GetProcessTimes(p.hProcess, &a, &b, &k, &u);
            auto ticks = [](FILETIME f) { return (uint64_t(f.dwHighDateTime) << 32) + f.dwLowDateTime; };
            if (!idleStart) {
                idleStart = elapsed;
                idleTime = ticks(k) + ticks(u);
            }
            idleEnd = elapsed;
            lastTime = ticks(k) + ticks(u);
        }
        if (soak && sec >= 14 && v.samples == 1)
            std::cout << "elapsed " << sec << " privateWS " << priv << " GDI " << gdi << " USER " << user
                      << "\n";
        if (sec >= 14)
            Sleep(90);
    }
    DWORD code = 0;
    GetExitCodeProcess(p.hProcess, &code);
    std::cout << "bucket privateWS totalWS privateCommit GDI USER samples\n";
    for (auto& [sec, v] : buckets)
        std::cout << sec << " " << v.privateWs << " " << v.ws << " " << v.commit << " " << v.gdi << " "
                  << v.user << " " << v.samples << "\n";
    std::cout << "exit " << code << " processes " << maxCount << " peak " << peak
              << " idle CPU (one core %) "
              << (lastTime - idleTime) / 100. / std::max<uint64_t>(1, idleEnd - idleStart) << "\n";
    CloseHandle(p.hProcess);
    CloseHandle(p.hThread);
    CloseHandle(job);
    if (desktop)
        CloseDesktop(desktop);
    return code || peak == 0 || peak >= 100000000 || buckets.size() < 12;
}
