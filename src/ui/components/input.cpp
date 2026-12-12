#include "app/controller.h"
#include <micula/text_box.h>

// No redirected EDIT child: a native child punches a rectangular hole in a composed window.
// Let Micula handle cursor movement, selection, clipboard and IME on the same HWND as the tile.
struct TextField final : micula::Window {
    micula::TextBox field;
    Box bounds{};
    const wchar_t* ClassName() const override {
        return L"DeskIslandNative";
    }
    const wchar_t* Title() const override {
        return L"";
    }
    explicit TextField(HWND window, int limit, LPCWSTR cue) {
        hwnd = window;
        field.host = this;
        field.maxLength = limit;
        field.placeholder = cue;
        SetWindowLongPtr(hwnd, GWLP_USERDATA, LONG_PTR(static_cast<micula::Window*>(this)));
    }
    ~TextField() override {
        if (IsWindow(hwnd) &&
            GetWindowLongPtr(hwnd, GWLP_USERDATA) == LONG_PTR(static_cast<micula::Window*>(this))) {
            SetWindowLongPtr(hwnd, GWLP_USERDATA, 0);
            ParkIme(false);
            caretTimer.Stop();
        }
        hwnd = nullptr;
    }
    void focusField(bool on) {
        active = on;
        if (on) {
            SetFocusTo(&field);
            field.focusT = 1;
        } else {
            SetFocusTo(nullptr);
            field.focusT = 0;
            caretTimer.Stop();
        }
    }
};
void Window::edit(Box b, int limit, LPCWSTR cue) {
    if (!input) {
        input = std::make_shared<TextField>(hwnd, limit, cue);
        if (kind == Search)
            input->field.onChange = [this](const Str&) { query(); };
    }
    input->dpi = GetDpiForWindow(hwnd);
    input->bounds = b;
    input->field.rect = b.rect();
}
void Window::focusInput() {
    if (input) {
        SetFocus(hwnd);
        input->focusField(true);
        redraw();
    }
}
Str Window::value() const {
    return input ? input->field.text : Str{};
}
void Window::setValue(const Str& v) {
    if (!input)
        return;
    input->field.SetText(v);
    if (kind == Search)
        query();
    redraw();
}
void Window::drawInput() {
    if (!input)
        return;
    static auto theme = micula::MakePalette(true);
    auto pal = theme;
    pal.accent = D2D1::ColorF(accent);
    pal.textDisabled = D2D1::ColorF(muted);
    if (kind == Search) {
        pal.controlBg = pal.controlBgHover = pal.controlBgInput = pal.controlStroke =
            pal.controlStrokeBottom = D2D1::ColorF(0u, 0.f);
        input->field.showAccentUnderline = false;
    }
    input->field.hoverT = input->bounds.has(mx, my) ? 1.f : 0.f;
    input->field.Paint({rt.get(), brush.get(), &input->fonts, &pal});
}
std::optional<LRESULT> Window::inputMessage(UINT m, WPARAM a, LPARAM b, float x, float y) {
    if (!input || app->editing)
        return {};
    auto& f = *input;
    bool inside = f.bounds.has(x, y);
    switch (m) {
    case WM_KILLFOCUS:
        if (f.focused)
            f.focusField(false);
        break;
    case WM_LBUTTONDOWN:
        if (!inside) {
            if (f.focused)
                f.focusField(false);
            break;
        }
        focusInput();
        f.field.OnPress(x, y);
        if (f.field.selecting)
            SetCapture(hwnd);
        f.WakeCaret();
        return 0;
    case WM_MOUSEMOVE:
        if (f.field.selecting && GetCapture() == hwnd) {
            f.field.OnDrag(x, y);
            f.WakeCaret();
            return 0;
        }
        if (inside)
            SetCursor(LoadCursor(nullptr, IDC_IBEAM));
        break;
    case WM_LBUTTONUP:
        if (f.field.selecting) {
            f.field.OnRelease();
            if (GetCapture() == hwnd)
                ReleaseCapture();
            redraw();
            return 0;
        }
        break;
    case WM_CAPTURECHANGED:
        f.field.OnRelease();
        break;
    case WM_TIMER:
        if (f.caretTimer.Handle(a))
            return 0;
        break;
    case WM_KEYDOWN:
        if (a == VK_ESCAPE || a == VK_RETURN)
            break;
        [[fallthrough]];
    case WM_CHAR:
    case WM_IME_CHAR:
    case WM_IME_SETCONTEXT:
    case WM_IME_STARTCOMPOSITION:
    case WM_IME_COMPOSITION:
    case WM_IME_ENDCOMPOSITION:
    case WM_IME_REQUEST:
        if (f.focused)
            return micula::Window::Proc(hwnd, m, a, b);
        break;
    }
    return {};
}
