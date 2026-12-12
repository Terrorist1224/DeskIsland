#include "app/controller.h"
#include <dwmapi.h>
#include <shellscalingapi.h>
Str executable() {
    wchar_t path[32768]{};
    DWORD length = GetModuleFileName(nullptr, path, 32768);
    if (!length || length >= 32768)
        throw std::runtime_error("Cannot resolve application path");
    return Str(path, length);
}
static constexpr auto key = LR"(Software\Microsoft\Windows\CurrentVersion\Run)";
static Str startupValue() {
    return L"\"" + executable() + L"\" --tray";
}
bool autoRun() {
    wchar_t buf[32768]{};
    DWORD n = sizeof buf;
    return RegGetValue(HKEY_CURRENT_USER, key, L"DeskIslandNative", RRF_RT_REG_SZ, nullptr, buf, &n) == 0 &&
           startupValue() == buf;
}
void startup(bool on) {
    auto cmd = startupValue();
    // Windows limits the entire Run command line, including quotes and arguments, to 260 characters.
    if (on && cmd.size() > 260) {
        MessageBox(nullptr, L"程序路径过长，无法设置登录启动。请选择较短的安装路径。", L"桌屿", MB_ICONERROR);
        return;
    }
    LSTATUS s = on ? RegSetKeyValue(HKEY_CURRENT_USER, key, L"DeskIslandNative", REG_SZ, cmd.c_str(),
                                    DWORD((cmd.size() + 1) * sizeof(wchar_t)))
                   : RegDeleteKeyValue(HKEY_CURRENT_USER, key, L"DeskIslandNative");
    if (s != ERROR_SUCCESS || autoRun() != on)
        MessageBox(nullptr, L"无法更改登录启动设置。", L"桌屿", MB_ICONERROR);
}
void attachDesktop(HWND h) {
    HWND owner = nullptr;
    EnumWindows(
        [](HWND w, LPARAM l) -> BOOL {
            if (!FindWindowEx(w, nullptr, L"SHELLDLL_DefView", nullptr))
                return TRUE;
            wchar_t name[64];
            GetClassName(w, name, 64);
            if (wcscmp(name, L"Progman") && wcscmp(name, L"WorkerW"))
                return TRUE;
            *reinterpret_cast<HWND*>(l) = w;
            return FALSE;
        },
        LPARAM(&owner));
    // Owner preserves per-monitor DPI. Parenting to WorkerW would change client coordinates.
    SetWindowLongPtr(h, GWLP_HWNDPARENT, LONG_PTR(owner));
    SetWindowPos(h, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}
void style(Window& w) {
    // No opaque system rectangle underneath the per-pixel rounded material.
    const auto material = DWMSBT_NONE;
    const auto corners = DWMWCP_DONOTROUND;
    const COLORREF border = DWMWA_COLOR_NONE;
    DwmSetWindowAttribute(w.hwnd, DWMWA_SYSTEMBACKDROP_TYPE, &material, sizeof material);
    DwmSetWindowAttribute(w.hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &corners, sizeof corners);
    DwmSetWindowAttribute(w.hwnd, DWMWA_BORDER_COLOR, &border, sizeof border);
}
struct Screen {
    MONITORINFOEX mi{};
    float dpi = 1;
};
static Screen screen(HMONITOR m) {
    Screen s;
    s.mi.cbSize = sizeof s.mi;
    GetMonitorInfo(m, &s.mi);
    UINT x = 96, y = 96;
    GetDpiForMonitor(m, MDT_EFFECTIVE_DPI, &x, &y);
    s.dpi = x / 96.f;
    return s;
}
void position(Window& w) {
    POINT point{};
    GetCursorPos(&point);
    auto s = screen(MonitorFromPoint(point, MONITOR_DEFAULTTONEAREST));
    RECT a = s.mi.rcWork;
    int x, y, width, height;
    if (w.kind == Alert) {
        a = s.mi.rcMonitor;
        x = a.left;
        y = a.top;
        width = a.right - x;
        height = a.bottom - y;
    } else if (w.kind == Control) {
        width = std::min(int(a.right - a.left), int(1000 * s.dpi));
        height = std::min(int(a.bottom - a.top), int(740 * s.dpi));
        x = (a.left + a.right - width) / 2;
        y = (a.top + a.bottom - height) / 2;
    } else {
        auto& t = w.app->state.tiles[w.kind];
        std::vector<Screen> list;
        EnumDisplayMonitors(
            nullptr, nullptr,
            [](HMONITOR m, HDC, LPRECT, LPARAM p) -> BOOL {
                reinterpret_cast<std::vector<Screen>*>(p)->push_back(screen(m));
                return TRUE;
            },
            LPARAM(&list));
        s = screen(MonitorFromPoint({}, MONITOR_DEFAULTTOPRIMARY));
        bool native = t.monitor.starts_with(L"\\\\.");
        for (auto& v : list)
            if (t.monitor == v.mi.szDevice ||
                (!native && t.monitor != L"primary" && PtInRect(&v.mi.rcMonitor, {t.x, t.y}))) {
                s = v;
                break;
            }
        a = s.mi.rcWork;
        int extra = 0;
        if (w.kind == Search && !w.app->editing && !w.value().empty()) {
            int cols = std::max(1, t.w / std::max(88, w.iconSize + 16));
            extra =
                w.app->results.empty()
                    ? 40
                    : std::min(3, (int(w.app->results.size()) + cols - 1) / cols) * (w.iconSize + 38) + 8;
            if (!w.error.empty())
                extra += 28;
        }
        width = int(t.w * s.dpi);
        height = int((t.h + extra) * s.dpi);
        x = std::clamp(int((native ? a.left : 0) + t.x * s.dpi), int(a.left),
                       std::max(int(a.left), int(a.right) - width));
        y = std::clamp(int((native ? a.top : 0) + t.y * s.dpi), int(a.top),
                       std::max(int(a.top), int(a.bottom) - height));
    }
    SetWindowPos(w.hwnd, w.kind == Alert ? HWND_TOPMOST : nullptr, x, y, width, height,
                 SWP_NOACTIVATE | (w.kind == Alert ? 0 : SWP_NOZORDER));
    w.layout();
}
void Window::finishLayout() {
    RECT r;
    GetWindowRect(hwnd, &r);
    auto s = screen(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST));
    State next = app->state;
    auto& t = next.tiles[kind];
    t.monitor = s.mi.szDevice;
    t.x = snap(int((r.left - s.mi.rcWork.left) / s.dpi));
    t.y = snap(int((r.top - s.mi.rcWork.top) / s.dpi));
    if (sizing)
        resizeTile(kind, t, int((r.right - r.left) / s.dpi + .5f), int((r.bottom - r.top) / s.dpi + .5f));
    app->commit(next);
    position(*this);
    app->win[Control].redraw();
}
