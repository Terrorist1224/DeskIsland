#include "app/controller.h"
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM a, LPARAM b) {
    // Slot zero is ours. Micula's keyboard/IME handler uses GWLP_USERDATA.
    auto* w = reinterpret_cast<Window*>(GetWindowLongPtr(h, 0));
    if (m == WM_NCCREATE) {
        w = static_cast<Window*>(reinterpret_cast<CREATESTRUCT*>(b)->lpCreateParams);
        w->hwnd = h;
        SetWindowLongPtr(h, 0, LONG_PTR(w));
    }
    if (!w)
        return DefWindowProc(h, m, a, b);
    try {
        return w->handle(m, a, b);
    } catch (...) {
        PostQuitMessage(3);
        return 0;
    }
}
void registerWindows() {
    WNDCLASS wc{};
    wc.cbWndExtra = sizeof(LONG_PTR);
    wc.lpfnWndProc = proc;
    wc.hInstance = GetModuleHandle(nullptr);
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hIcon = LoadIcon(GetModuleHandle(nullptr), MAKEINTRESOURCE(101));
    wc.lpszClassName = L"DeskIslandNative";
    winrt::check_bool(RegisterClass(&wc));
}
void Window::create(Controller* c, Kind k) {
    app = c;
    kind = k;
    auto flags = k == Control ? WS_EX_APPWINDOW : WS_EX_TOOLWINDOW;
    winrt::check_bool(CreateWindowEx(flags | (k == Host ? 0 : WS_EX_NOREDIRECTIONBITMAP),
                                     L"DeskIslandNative", titles[k], WS_POPUP | WS_CLIPCHILDREN, 0, 0, 1, 1,
                                     nullptr, nullptr, GetModuleHandle(nullptr), this));
    if (k == Host)
        return;
    style(*this);
    position(*this);
}
void Window::updateTip() {
    Str text;
    for (auto i = hits.rbegin(); i != hits.rend(); ++i)
        if (i->box.has(mx, my)) {
            text = i->tip;
            break;
        }
    if (text == tipText)
        return;
    if (!tooltip) {
        tooltip =
            CreateWindowEx(WS_EX_TOPMOST, TOOLTIPS_CLASS, nullptr, WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX,
                           0, 0, 0, 0, hwnd, nullptr, GetModuleHandle(nullptr), nullptr);
        SendMessage(tooltip, TTM_SETMAXTIPWIDTH, 0, int(460 * scale));
    }
    TOOLINFO t{sizeof t};
    t.hwnd = hwnd;
    t.uId = 1;
    t.uFlags = TTF_SUBCLASS;
    GetClientRect(hwnd, &t.rect);
    SendMessage(tooltip, TTM_DELTOOL, 0, LPARAM(&t));
    tipText = text;
    if (!text.empty()) {
        t.lpszText = tipText.data();
        SendMessage(tooltip, TTM_ADDTOOL, 0, LPARAM(&t));
    }
}
void Window::clearInput() {
    input.reset();
    clearPickers();
}
void Window::clearPickers() {
    for (auto p : {date, time})
        if (p)
            DestroyWindow(p);
    date = time = nullptr;
    if (pickerFont)
        DeleteObject(pickerFont);
    pickerFont = nullptr;
}
void Window::destroy() {
    if (!hwnd)
        return;
    if (tooltip)
        DestroyWindow(tooltip);
    clearInput();
    DestroyWindow(hwnd);
    *this = Window{};
}
void Window::redraw() {
    if (hwnd)
        InvalidateRect(hwnd, nullptr, FALSE);
}
void Window::reset() {
    if (kind == Search) {
        app->results.clear();
        app->index.close();
    }
    if (kind == Timer) {
        animateTimer(false);
        jumps = {};
    }
    clearInput();
    page = scroll = color = 0;
    error.clear();
    choice = drag = -1;
    remind = false;
    KillTimer(hwnd, 5);
    if (kind == Search)
        position(*this);
    else
        layout();
    redraw();
}
void Window::dismiss() {
    if (kind == Control) {
        if (app->editing)
            app->editMode(false);
        destroy();
    } else if (kind == Alert) {
        app->notices.clear();
        app->preview = false;
        destroy();
    } else if (app->editing)
        app->editMode(false);
    else
        reset();
}
static LRESULT CALLBACK child(HWND h, UINT m, WPARAM a, LPARAM b, UINT_PTR, DWORD_PTR p) {
    auto& w = *reinterpret_cast<Window*>(p);
    if (m == WM_KEYDOWN && a == VK_ESCAPE) {
        PostMessage(w.hwnd, WM_KEYDOWN, VK_ESCAPE, 0);
        return 0;
    }
    if (m == WM_KEYDOWN && a == VK_RETURN && w.kind != Search) {
        PostMessage(w.hwnd, WM_KEYDOWN, VK_RETURN, 0);
        return 0;
    }
    if (m == WM_CHAR && (a == VK_RETURN || a == VK_ESCAPE))
        return 0;
    return DefSubclassProc(h, m, a, b);
}
void Window::pickers(Box b) {
    if (!date) {
        SYSTEMTIME st;
        FILETIME ft;
        GetSystemTimeAsFileTime(&ft);
        ULARGE_INTEGER n{ft.dwLowDateTime, ft.dwHighDateTime};
        n.QuadPart += 600000000;
        ft = {n.LowPart, n.HighPart};
        SYSTEMTIME utc;
        FileTimeToSystemTime(&ft, &utc);
        SystemTimeToTzSpecificLocalTime(nullptr, &utc, &st);
        for (auto p : {&date, &time}) {
            // Give the system date and time pickers their own redirected surface.
            *p = CreateWindowEx(WS_EX_LAYERED, DATETIMEPICK_CLASS, nullptr,
                                WS_CHILD | WS_VISIBLE | (p == &time ? DTS_TIMEFORMAT : DTS_SHORTDATEFORMAT),
                                0, 0, 1, 1, hwnd, nullptr, GetModuleHandle(nullptr), nullptr);
            SetLayeredWindowAttributes(*p, 0, 246, LWA_ALPHA);
            DateTime_SetFormat(*p, p == &date ? L"yyyy-MM-dd" : L"HH:mm:ss");
            DateTime_SetSystemtime(*p, GDT_VALID, &st);
            SetWindowSubclass(*p, child, 1, DWORD_PTR(this));
        }
    }
    auto oldFont = pickerFont;
    pickerFont = CreateFont(-int(12 * scale), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0,
                            0, CLEARTYPE_QUALITY, 0, L"Microsoft YaHei UI");
    for (auto p : {date, time}) {
        SendMessage(p, WM_SETFONT, WPARAM(pickerFont), FALSE);
        int width = int(b.w * scale), height = int(24 * scale);
        MoveWindow(p, int(b.x * scale), int((b.y + (p == date ? 0 : 26)) * scale), width, height, TRUE);
        int d = int(9 * scale);
        auto clip = CreateRoundRectRgn(0, 0, width + 1, height + 1, d, d);
        if (clip && !SetWindowRgn(p, clip, TRUE))
            DeleteObject(clip);
    }
    if (oldFont)
        DeleteObject(oldFont);
}
void Window::layout() {
    if (!hwnd || kind == Host)
        return;
    RECT r;
    GetClientRect(hwnd, &r);
    scale = GetDpiForWindow(hwnd) / 96.f;
    w = r.right / scale;
    h = r.bottom / scale;
    if (app->editing && kind < Control)
        return;
    if (kind == Search)
        edit({29, app->state.tiles[Search].h / 2.f - 16, w - 42, 32}, 255, L"搜索桌面");
    if (kind == Todo && page) {
        edit({10, 7, w - 20, 27}, 2000, L"输入待办事项");
        if (remind)
            pickers({12, 65, w - 24, 48});
    }
    if (kind == Timer && page == 2)
        edit({10, 35, w - 20, 26}, 40, L"预设名称");
}
void Window::draw() {
    if (IsIconic(hwnd) || kind == Host)
        return;
    begin(hwnd, kind);
    if (kind == Control)
        control();
    if (kind == Alert)
        alert();
    if (kind == Search)
        search();
    if (kind == Todo)
        todo();
    if (kind == Audio)
        audio();
    if (kind == Timer)
        countdown();
    drawInput();
    bool editing = kind < Control && app->editing;
    if (editing) {
        hits.clear();
        box({0, 0, w, h}, dark, .40f, glassRadius);
        label({0, 0, w, h}, titles[kind], 15, ink, true, true);
        label({w - 32, h - 31, 30, 29}, L"◢", 15, accent, true);
    }
    if (kind != Alert)
        box({0, 0, w, h}, ink, editing ? .9f : rimOpacity, glassRadius, true);
    if (!error.empty() && kind != Search) {
        box({5, h - 30, w - 10, 26}, 0x572d35, .98f);
        label({8, h - 30, w - 16, 26}, error, 12, ink, true);
    }
    end();
}
// Positive steps select the row below, matching clicks and the Down key.
void Window::wheel(int d, float x, float y) {
    if (app->editing && kind < Control)
        return;
    if (kind == Timer && page != 1 && app->clock.phase == Countdown::Ready) {
        int col = std::clamp(int(x * 3 / w), 0, 2);
        if (page == 2)
            draft = adjust(draft, col, d);
        else {
            State s = app->state;
            s.seconds = adjust(s.seconds, col, d);
            if (!app->commit(std::move(s)))
                return;
        }
        jumpWheel(col, d);
    } else if (kind == Timer && app->clock.phase != Countdown::Ready)
        scroll =
            std::clamp(scroll + d * 18, 0, std::max(0, int(app->clock.name.size() * w * .08f - w * .44f)));
    else if (kind == Todo && page)
        return;
    else
        scroll = std::max(0, scroll + d);
    (void)y;
    redraw();
}
LRESULT Window::handle(UINT m, WPARAM a, LPARAM b) {
    if (kind == Host)
        return app->host(m, a, b);
    float x = GET_X_LPARAM(b) / scale, y = GET_Y_LPARAM(b) / scale;
    if (auto result = inputMessage(m, a, b, x, y))
        return *result;
    switch (m) {
    case WM_NCHITTEST:
        if (kind != Alert && w >= 2 * glassRadius && h >= 2 * glassRadius) {
            POINT pt{GET_X_LPARAM(b), GET_Y_LPARAM(b)};
            ScreenToClient(hwnd, &pt);
            const float dx =
                std::max(0.f, glassRadius - std::min(pt.x + .5f, w * scale - pt.x - .5f) / scale);
            const float dy =
                std::max(0.f, glassRadius - std::min(pt.y + .5f, h * scale - pt.y - .5f) / scale);
            if (dx * dx + dy * dy > glassRadius * glassRadius)
                return HTTRANSPARENT;
        }
        break;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        BeginPaint(hwnd, &ps);
        draw();
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_SIZE:
        redraw();
        return 0;
    case WM_DPICHANGED: {
        auto r = (RECT*)b;
        SetWindowPos(hwnd, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top,
                     SWP_NOACTIVATE | SWP_NOZORDER);
        layout();
        return 0;
    }
    case WM_CLOSE:
        dismiss();
        return 0;
    case WM_TIMER:
        if (a == 5) {
            KillTimer(hwnd, 5);
            error.clear();
        }
        if (a == 6 && drag >= 0) {
            scroll = std::max(0, scroll + (my < 25 ? -1 : 1));
        }
        redraw();
        return 0;
    case WM_ACTIVATE:
        if (LOWORD(a) == WA_INACTIVE && !app->editing && !app->opening) {
            if (kind == Search && input && !value().empty())
                setValue(L"");
            if (GetCapture() == hwnd)
                ReleaseCapture();
            if (kind == Audio || kind == Todo) {
                choice = -1;
                if (kind == Audio)
                    page = scroll = 0;
                redraw();
            }
        }
        break;
    case WM_KEYDOWN:
        if (a == VK_ESCAPE) {
            if (GetCapture() == hwnd) {
                ReleaseCapture();
                choice = -1;
                redraw();
                return 0;
            }
            dismiss();
            return 0;
        }
        if (kind == Audio && page) {
            int count = int(app->devices[page - 1].list.size());
            if (count && a == VK_RETURN && choice >= 0 && choice < count)
                chooseDevice(choice);
            else if (count && (a == VK_DOWN || a == VK_UP)) {
                choice = std::clamp(choice + (a == VK_DOWN ? 1 : -1), 0, count - 1);
                scroll = choice;
                redraw();
            }
        }
        if (a == VK_RETURN && kind == Todo && page)
            saveTodo();
        if (a == VK_RETURN && kind == Timer && page == 2)
            savePreset();
        if (kind == Timer && (a == VK_UP || a == VK_DOWN))
            wheel(a == VK_UP ? -1 : 1, mx, my);
        return 0;
    case WM_MOUSEWHEEL: {
        POINT p{GET_X_LPARAM(b), GET_Y_LPARAM(b)};
        ScreenToClient(hwnd, &p);
        wheel(GET_WHEEL_DELTA_WPARAM(a) > 0 ? -1 : 1, p.x / scale, p.y / scale);
        return 0;
    }
    case WM_LBUTTONDOWN: {
        if (kind == Control && y < 54 && x < w - 100) {
            SendMessage(hwnd, WM_NCLBUTTONDOWN, HTCAPTION, 0);
            return 0;
        }
        SetFocus(hwnd);
        GetCursorPos(&down);
        GetWindowRect(hwnd, &original);
        moved = false;
        if (app->editing && kind < Control) {
            sizing = x > w - 32 && y > h - 32;
            SetCapture(hwnd);
            return 0;
        }
        if (kind == Timer && page != 1 && app->clock.phase == Countdown::Ready && y > (page ? 61 : 36) &&
            y < h - 44) {
            drag = std::clamp(int(x * 3 / w), 0, 2);
            SetCapture(hwnd);
        }
        if (kind == Todo && !page && y >= 8 && y < h - 40) {
            int i = scroll + int((y - 8) / 46);
            if (i < int(app->state.tasks.size())) {
                drag = i;
                SetCapture(hwnd);
            }
        }
        return 0;
    }
    case WM_MOUSEMOVE: {
        mx = x;
        my = y;
        updateTip();
        TRACKMOUSEEVENT e{sizeof e, TME_LEAVE, hwnd};
        TrackMouseEvent(&e);
        if (GetCapture() == hwnd) {
            POINT p;
            GetCursorPos(&p);
            int dx = p.x - down.x, dy = p.y - down.y;
            moved |= abs(dx) + abs(dy) > 4;
            if (app->editing && kind < Control) {
                auto t = app->state.tiles[kind];
                if (sizing)
                    dragResize(kind, t, int(dx / scale), int(dy / scale));
                SetWindowPos(hwnd, nullptr, original.left + (sizing ? 0 : dx),
                             original.top + (sizing ? 0 : dy), int(t.w * scale), int(t.h * scale),
                             SWP_NOZORDER | SWP_NOACTIVATE);
            } else if (kind == Timer && drag >= 0) {
                if (abs(dy) > int(16 * scale)) {
                    wheel(dy > 0 ? -1 : 1, (drag + .5f) * w / 3, y);
                    down = p;
                }
            } else if (drag >= 0 && moved) {
                if (y < 25 || y > h - 52)
                    SetTimer(hwnd, 6, 120, nullptr);
                else
                    KillTimer(hwnd, 6);
            }
        }
        redraw();
        return 0;
    }
    case WM_MOUSELEAVE:
        mx = my = -1;
        updateTip();
        redraw();
        return 0;
    case WM_CAPTURECHANGED:
        drag = -1;
        KillTimer(hwnd, 6);
        return 0;
    case WM_LBUTTONUP: {
        if (GetCapture() == hwnd) {
            int from = drag;
            ReleaseCapture();
            if (app->editing && kind < Control) {
                finishLayout();
                return 0;
            }
            if (kind == Timer && moved)
                return 0;
            if (moved && from >= 0) {
                auto s = app->state;
                if (reorder(s.tasks, from,
                            std::clamp(scroll + int((y - 8) / 46), 0, int(s.tasks.size()) - 1)))
                    app->commit(s);
                choice = -1;
                redraw();
                return 0;
            }
        }
        if (kind < Control && app->editing)
            return 0;
        for (auto i = hits.rbegin(); i != hits.rend(); ++i)
            if (i->box.has(x, y)) {
                auto action = i->action;
                action();
                redraw();
                return 0;
            }
        if (kind == Search && input)
            focusInput();
        if (kind == Todo || kind == Audio) {
            choice = -1;
            if (kind == Audio)
                page = scroll = 0;
            redraw();
        }
        return 0;
    }
    }
    return DefWindowProc(hwnd, m, a, b);
}
