#include "controller.h"
#include <commdlg.h>
#include <wtsapi32.h>
void Controller::init(bool hidden) {
    taskbar = RegisterWindowMessage(L"TaskbarCreated");
    BOOL animations = TRUE;
    SystemParametersInfo(SPI_GETCLIENTAREAANIMATION, 0, &animations, 0);
    animated = !!animations;
    win[Host].create(this, Host);
    WTSRegisterSessionNotification(win[Host].hwnd, NOTIFY_FOR_THIS_SESSION);
    tray(true);
    tick(true);
    sync();
    if (!hidden)
        showControl();
    if (probing)
        SetTimer(win[Host].hwnd, 99, 1300, nullptr);
}
void Controller::tray(bool add) {
    if (probing)
        return;
    NOTIFYICONDATA n{sizeof n};
    n.hWnd = win[Host].hwnd;
    n.uID = 1;
    n.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    n.uCallbackMessage = trayMsg;
    n.hIcon = LoadIcon(GetModuleHandle(nullptr), MAKEINTRESOURCE(101));
    wcscpy_s(n.szTip, L"桌屿 DeskIsland");
    // Explorer may not have created its notification area at logon yet.
    KillTimer(n.hWnd, 8);
    if (Shell_NotifyIcon(add ? NIM_ADD : NIM_DELETE, &n) || !add || Shell_NotifyIcon(NIM_MODIFY, &n)) {
        trayRetries = 0;
        return;
    }
    if (++trayRetries <= 10 && SetTimer(n.hWnd, 8, 1000, nullptr))
        return;
    trayRetries = 0;
    showControl();
}
void Controller::quit() {
    tray(false);
    WTSUnRegisterSessionNotification(win[Host].hwnd);
    watchAudio(nullptr, 0);
    for (auto& w : win)
        w.destroy();
    PostQuitMessage(0);
}
void Controller::showControl() {
    auto& w = win[Control];
    if (!w.hwnd)
        w.create(this, Control);
    ShowWindow(w.hwnd, SW_RESTORE);
    SetForegroundWindow(w.hwnd);
    w.redraw();
}
bool Controller::commit(State next, bool backup) {
    try {
        if (!probing)
            saveState(file, next, backup);
        state = std::move(next);
        schedule();
        return true;
    } catch (...) {
        if (!probing)
            MessageBox(nullptr, L"保存失败，已保留原数据。请检查磁盘空间、文件权限和内容。", L"桌屿",
                       MB_ICONERROR);
        return false;
    }
}
void Controller::importFile() {
    WCHAR path[32768]{};
    OPENFILENAME o{sizeof o};
    o.hwndOwner = win[Control].hwnd;
    o.lpstrFile = path;
    o.nMaxFile = 32768;
    o.lpstrFilter = L"DeskIsland JSON\0*.json\0\0";
    o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
    if (!GetOpenFileName(&o))
        return;
    try {
        if (fs::exists(file) && fs::equivalent(file, path))
            throw 1;
        auto s = loadState(path, true);
        int count = 0;
        for (auto& t : s.tiles)
            count += t.enabled;
        auto text = std::format(
            L"启用 {} 块磁贴，{} 项待办，{} "
            L"个倒计时预设。\n将替换当前布局和内容，停止当前计时，已有配置先备份。旧文件保留。\n确认导入？",
            count, s.tasks.size(), s.presets.size());
        if (MessageBox(o.hwndOwner, text.c_str(), L"导入旧版数据", MB_YESNO | MB_DEFBUTTON2) != IDYES)
            return;
        if (!commit(s, true))
            return;
        clock = {};
        for (int i = 0; i < 4; i++)
            win[i].destroy();
        index.close();
        results.clear();
        notices.clear();
        win[Alert].destroy();
        tick(true);
        sync();
    } catch (...) {
        MessageBox(o.hwndOwner, L"请选择含四项功能中至少一项的有效旧版配置。", L"导入失败", MB_ICONERROR);
    }
}
void Controller::readDevices() {
    try {
        devices = readAudio();
    } catch (...) {
        devices = {};
        win[Audio].error = L"音频服务不可用";
    }
    win[Audio].redraw();
    win[Control].redraw();
}
void Controller::sync() {
    for (int i = 0; i < 4; i++) {
        auto& w = win[i];
        if (w.hwnd && !IsWindow(w.hwnd)) {
            if (w.pickerFont)
                DeleteObject(w.pickerFont);
            w = Window{};
        }
        if (!state.tiles[i].enabled) {
            if (i == Timer)
                clock = {};
            if (i == Search) {
                index.close();
                results.clear();
            }
            w.destroy();
            continue;
        }
        if (!w.hwnd)
            w.create(this, Kind(i));
        else {
            if (IsIconic(w.hwnd))
                ShowWindow(w.hwnd, SW_SHOWNOACTIVATE);
            position(w);
        }
        if (!editing)
            attachDesktop(w.hwnd);
        ShowWindow(w.hwnd, SW_SHOWNOACTIVATE);
        w.redraw();
    }
    try {
        watchAudio(win[Audio].hwnd ? win[Host].hwnd : nullptr, audioMsg);
        if (win[Audio].hwnd)
            readDevices();
    } catch (...) {
        win[Audio].error = L"音频通知不可用";
    }
    win[Control].redraw();
    schedule();
}
void Controller::editMode(bool on) {
    editing = on;
    for (int i = 0; i < 4; i++)
        if (auto& w = win[i]; w.hwnd) {
            w.reset();
            if (on) {
                SetWindowLongPtr(w.hwnd, GWLP_HWNDPARENT, 0);
                SetWindowPos(w.hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            } else {
                SetWindowPos(w.hwnd, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
                attachDesktop(w.hwnd);
            }
            position(w);
            w.redraw();
        }
    win[Control].redraw();
}
void Controller::schedule() {
    HWND h = win[Host].hwnd;
    if (!h)
        return;
    KillTimer(h, 1);
    KillTimer(h, 2);
    int64_t due = nextTask(state.tasks);
    if (due != INT64_MAX)
        SetTimer(h, 1, UINT(std::clamp<int64_t>(due - wall(), 10, INT_MAX)), nullptr);
    if (clock.phase == Countdown::Running && !locked) {
        auto left = clock.remaining(GetTickCount64());
        SetTimer(h, 2, UINT(std::clamp<int64_t>(left, 10, animated ? 80 : 250)), nullptr);
    }
}
void Controller::tick(bool missed) {
    auto ms = wall();
    bool show = false;
    if (nextTask(state.tasks) <= ms) {
        State next = state;
        auto ready = checkTasks(next.tasks, ms, !missed && !locked && state.tiles[Todo].enabled);
        if (commit(next)) {
            if (!ready.empty()) {
                if (preview)
                    notices.clear();
                notices.insert(notices.end(), ready.begin(), ready.end());
                show = true;
            }
            win[Todo].redraw();
        } else {
            KillTimer(win[Host].hwnd, 1);
            return;
        }
    }
    if (!locked && clock.expire(GetTickCount64())) {
        if (preview && !show)
            notices.clear();
        notices.push_back(
            {L"clock", clock.name.empty() ? L"倒计时结束" : clock.name + L" 结束", colors[clock.color]});
        show = true;
    }
    if (show)
        showAlert(false);
    win[Timer].redraw();
    schedule();
}
void Controller::showAlert(bool sample) {
    auto& w = win[Alert];
    if (sample && !w.hwnd)
        notices = {{L"sample", L"预览示例 · 待办提醒", L"yellow"}};
    if (!w.hwnd || !sample)
        preview = sample;
    if (!w.hwnd) {
        w.create(this, Alert);
        SetTimer(w.hwnd, 4, 1000, nullptr);
    }
    ShowWindow(w.hwnd, SW_SHOW);
    SetForegroundWindow(w.hwnd);
    w.redraw();
}
LRESULT Controller::host(UINT m, WPARAM a, LPARAM b) {
    auto h = win[Host].hwnd;
    if (taskbar && m == taskbar) {
        tray(true);
        SetTimer(h, 3, 900, nullptr);
        return 0;
    }
    switch (m) {
    case WM_CLOSE:
        quit();
        return 0;
    case WM_TIMER:
        if (a == 8)
            tray(true);
        else if (a == 99)
            probe();
        else if (a == 3) {
            KillTimer(h, 3);
            sync();
        } else
            tick();
        return 0;
    case WM_DISPLAYCHANGE:
        SetTimer(h, 3, 500, nullptr);
        return 0;
    case WM_TIMECHANGE:
        tick(true);
        return 0;
    case WM_WTSSESSION_CHANGE:
        if (a == WTS_SESSION_LOCK || a == WTS_SESSION_UNLOCK) {
            locked = a == WTS_SESSION_LOCK;
            tick(true);
        }
        return 0;
    case WM_POWERBROADCAST:
        if (a == PBT_APMRESUMEAUTOMATIC || a == PBT_APMRESUMESUSPEND)
            tick(true);
        return TRUE;
    case audioMsg:
        if (win[Audio].hwnd)
            readDevices();
        return 0;
    case searchMsg:
        if (win[Search].hwnd) {
            if (a)
                win[Search].refreshResults();
            else
                win[Search].redraw();
        }
        return 0;
    case trayMsg:
        if (b == WM_LBUTTONUP)
            showControl();
        if (b == WM_RBUTTONUP) {
            auto menu = CreatePopupMenu();
            AppendMenu(menu, 0, 1, L"打开桌屿");
            AppendMenu(menu, 0, 2, editing ? L"完成编辑" : L"编辑桌面");
            AppendMenu(menu, 0, 3, L"退出");
            POINT pt;
            GetCursorPos(&pt);
            SetForegroundWindow(h);
            auto id = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, h, nullptr);
            DestroyMenu(menu);
            if (id == 1)
                showControl();
            if (id == 2)
                editMode(!editing);
            if (id == 3)
                quit();
        }
        return 0;
    }
    return DefWindowProc(h, m, a, b);
}
// The probe only drives this process's own windows. No system settings or user data are written.
void Controller::probe() {
    if (snapshots) {
        for (auto k : {Search, Todo, Audio, Timer, Control}) {
            auto& v = win[k];
            v.snapshot = file.parent_path() / (Str(k == Control ? L"control" : types[k]) + L".bmp");
            v.draw();
            if (!v.snapshot.empty() ||
                (k >= Todo && k <= Timer && std::abs(v.h - minTileHeight) * v.scale >= 1))
                throw std::runtime_error("tile snapshot");
        }
        auto& search = win[Search];
        search.reset();
        search.focusInput();
        SendMessage(search.hwnd, WM_CHAR, L'测', 0);
        if (search.value() != L"测" || search.h <= state.tiles[Search].h)
            throw std::runtime_error("search input");
        search.snapshot = file.parent_path() / L"expanded.bmp";
        search.draw();
        search.reset();
        search.draw();
        if (!search.snapshot.empty() || std::abs(search.h - state.tiles[Search].h) * search.scale >= 1 ||
            !search.value().empty())
            throw std::runtime_error("search resize");
        auto& todo = win[Todo];
        todo.page = 1;
        todo.remind = true;
        todo.layout();
        todo.setValue(L"测试事项");
        todo.saveTodo();
        if (state.tasks.size() != 3 || state.tasks.back().due < wall())
            throw std::runtime_error("date controls");
        auto& timer = win[Timer];
        timer.page = 2;
        timer.layout();
        timer.draft = 45;
        timer.setValue(L"测试预设");
        timer.savePreset();
        if (state.presets.size() != 1)
            throw std::runtime_error("preset");
        editMode(true);
        editMode(false);
        win[Timer].runTimer(45, L"示例");
        win[Timer].snapshot = file.parent_path() / L"running.bmp";
        win[Timer].draw();
        for (auto k : {Search, Todo, Audio, Timer}) {
            auto& v = win[k];
            v.destroy();
        }
        sync();
        for (auto k : {Search, Todo, Audio, Timer})
            if (!IsWindow(win[k].hwnd))
                throw std::runtime_error("reopen failed");
        quit();
        return;
    }
    switch (++step) {
    case 1:
        win[Control].destroy();
        break;
    case 2:
        showControl();
        win[Audio].page = 1;
        win[Audio].redraw();
        break;
    case 3:
        win[Search].setValue(L"a");
        win[Timer].runTimer(2, L"测试");
        break;
    case 4: {
        // Exercise the real filter and result grid using in-memory names, without creating desktop files.
        std::vector<Entry> many;
        many.reserve(10000);
        auto path = executable();
        for (int i = 0; i < 10000; i++)
            many.push_back({L"测试 Alpha " + std::to_wstring(i), path});
        for (auto q : {L"A", L"al", L"Alpha", L"Alpha 2", L"a"})
            results = filter(many, q);
        position(win[Search]);
        win[Search].draw();
        showAlert(true);
        break;
    }
    case 6:
        win[Alert].dismiss();
        win[Control].destroy();
        win[Search].reset();
        clock = {};
        win[Timer].redraw();
        SetTimer(win[Host].hwnd, 99, wcsstr(GetCommandLine(), L"--soak") ? 28800000 : 64000, nullptr);
        break;
    case 7:
        quit();
        break;
    }
}
