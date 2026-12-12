#include "controller.h"
#include <objbase.h>
int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR args, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    bool probe = wcsstr(args, L"--probe") != nullptr;
    HANDLE mutex = CreateMutex(
        nullptr, FALSE,
        probe ? (wcsstr(args, L"--soak") ? L"Local\\DeskIslandSoak" : L"Local\\DeskIslandNativeProbe")
              : L"Local\\DeskIslandNative");
    if (!mutex)
        return 2;
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        if (!probe && !wcsstr(args, L"--tray"))
            if (auto h = FindWindow(L"DeskIslandNative", L"DeskIsland")) {
                DWORD id;
                GetWindowThreadProcessId(h, &id);
                AllowSetForegroundWindow(id);
                PostMessage(h, trayMsg, 0, WM_LBUTTONUP);
            }
        CloseHandle(mutex);
        return probe ? 4 : 0;
    }
    int code = 0;
    winrt::init_apartment(winrt::apartment_type::single_threaded);
    try {
        const auto exeDir = fs::path(executable()).parent_path();
        auto root = exeDir;
        // Only a working checkout uses .tmp/build/<configuration> and the project's existing data.
        const auto build = root.parent_path();
        if (build.filename() == L"build" && build.parent_path().filename() == L".tmp" &&
            fs::is_regular_file(build / L"CMakeCache.txt") &&
            fs::is_regular_file(build.parent_path().parent_path() / L"start.cmd"))
            root = build.parent_path().parent_path();
        auto data = probe ? root / L".tmp" / L"probe" : root / L"data";
        INITCOMMONCONTROLSEX cc{sizeof cc, ICC_DATE_CLASSES | ICC_STANDARD_CLASSES};
        InitCommonControlsEx(&cc);
        graphics(true);
        registerWindows();
        srand(GetTickCount());
        Controller c;
        c.development = root != exeDir;
        c.probing = probe;
        c.snapshots = probe && wcsstr(args, L"--snapshot");
        if (c.snapshots) {
            fs::create_directories(data);
            c.state.tiles[Todo].w = 160;
            c.state.tasks = {{L"test", L"示例 · 安排会议", L"blue"}, {L"test2", L"示例 · 阅读", L"yellow"}};
            c.state.seconds = 360;
        }
        c.file = data / L"deskisland.json";
        if (!probe && fs::exists(c.file)) {
            c.state = loadState(c.file);
            if (upgradeDefaultLayout(c.state))
                saveState(c.file, c.state, true);
        }
        c.init(wcsstr(args, L"--tray") != nullptr);
        MSG m{};
        while (GetMessage(&m, nullptr, 0, 0) > 0) {
            if (m.message == WM_KEYDOWN && m.wParam == VK_ESCAPE && c.editing) {
                c.editMode(false);
                continue;
            }
            TranslateMessage(&m);
            DispatchMessage(&m);
        }
        code = int(m.wParam);
    } catch (...) {
        code = 1;
        if (!probe)
            MessageBox(nullptr, L"启动失败，请检查 data 目录的读写权限、配置文件和系统图形支持。",
                       L"桌屿", MB_ICONERROR);
    }
    graphics(false);
    winrt::uninit_apartment();
    CloseHandle(mutex);
    return code;
}
