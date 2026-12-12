#pragma once
#include "ui/theme/theme.h"
#include "core/store.h"
#include <windows.h>
#include <d2d1_1.h>
#include <dwrite.h>
#include <wincodec.h>
#include <winrt/base.h>
#include <functional>
using Fn = std::function<void()>;
struct Box {
    float x, y, w, h;
    bool has(float a, float b) const {
        return a >= x && a < x + w && b >= y && b < y + h;
    }
    D2D1_RECT_F rect() const {
        return {x, y, x + w, y + h};
    }
};
struct Hit {
    Box box;
    Fn action;
    Str tip;
};
struct SurfaceHandle;
struct Canvas {
    std::shared_ptr<SurfaceHandle> surface;
    void magnifier(Box);
    void toggle(Box, bool, Fn);
    winrt::com_ptr<ID2D1DeviceContext> rt;
    winrt::com_ptr<ID2D1SolidColorBrush> brush;
    std::vector<Hit> hits;
    float w = 0, h = 0, scale = 1, mx = -1, my = -1;
    fs::path snapshot;
    void begin(HWND, Kind);
    void glass(float width, float height, bool control);
    void end();
    void discard();
    ID2D1Brush* paint(Color, float = 1);
    void box(Box, Color, float opacity = 1, float radius = 8, bool line = false);
    void label(Box, const Str&, float size = 14, Color = ink, bool center = false, bool bold = false,
               int match = -1, int count = 0, bool wrap = false);
    void action(Box, Fn, Str tip = {});
    void button(Box, const Str&, Fn, bool active = false, Color = ink, float size = 14);
    void image(Box, HBITMAP);
    void ring(float x, float y, float r, float ratio, Color color, float opacity);
};
void graphics(bool start);
Str durationText(int);
Str dateText(int64_t, bool full = true);
