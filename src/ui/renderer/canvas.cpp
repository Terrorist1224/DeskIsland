#include "app/controller.h"
#include "platform/glass.h"
#include <micula/button.h>
#include <fstream>
#include <micula/progress_ring.h>
#include <micula/toggle_switch.h>
using namespace D2D1;
struct SurfaceHandle : micula::Surface {
    std::shared_ptr<GlassHost> host;
    winrt::com_ptr<ID2D1LinearGradientBrush> tint;
    micula::ProgressRing progress;
    ~SurfaceHandle() {
        host.reset();
        ReleaseDevice();
    }
};
static micula::Palette& theme() {
    static auto p = micula::MakePalette(true);
    return p;
}
static micula::Painter painter(Canvas& c, const micula::Palette& pal) {
    return {c.rt.get(), c.brush.get(), &micula::CurrentFonts(), &pal};
}
using namespace winrt;

static com_ptr<IDWriteFactory> write;
static com_ptr<IWICImagingFactory> wic;
void graphics(bool start) {
    if (!start) {
        shutdownGlass();
        wic = nullptr;
        micula::CurrentFonts().Release();
        write = nullptr;
        return;
    }
    initGlass();
    check_hresult(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                      reinterpret_cast<IUnknown**>(write.put())));
    if (!micula::CurrentFonts().Create(write.get()))
        throw std::runtime_error("fonts");
    wic = create_instance<IWICImagingFactory>(CLSID_WICImagingFactory);
}
void Canvas::discard() {
    rt = nullptr;
    brush = nullptr;
    surface.reset();
    hits.clear();
}
void Canvas::begin(HWND hwnd, Kind kind) {
    RECT r{};
    GetClientRect(hwnd, &r);
    scale = GetDpiForWindow(hwnd) / 96.f;
    w = r.right / scale;
    h = r.bottom / scale;
    float radius = kind == Alert ? 0.f : glassRadius;
    const bool resized = !surface || rt->GetPixelSize().width != UINT(r.right) ||
                         rt->GetPixelSize().height != UINT(r.bottom) ||
                         surface->dpi != GetDpiForWindow(hwnd);
    if (!surface) {
        surface = std::make_shared<SurfaceHandle>();
        surface->hwnd = hwnd;
        surface->dpi = GetDpiForWindow(hwnd);
        surface->host = createGlass(hwnd);
        if (!surface->CreateDevice(bool(surface->host)))
            throw std::runtime_error("Micula");
        if (surface->host && !bindGlass(*surface->host, surface->swap)) {
            surface->host.reset();
            surface->ReleaseDevice();
            if (!surface->CreateDevice())
                throw std::runtime_error("Micula fallback");
        }
        rt.copy_from(surface->dc);
        brush.copy_from(surface->brush);
    } else if (resized) {
        surface->dpi = GetDpiForWindow(hwnd);
        surface->Resize();
    }
    if (surface->host && resized)
        resizeGlass(*surface->host, float(r.right), float(r.bottom), radius * scale);
    hits.clear();
    rt->SetDpi(scale * 96, scale * 96);
    rt->BeginDraw();
    rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    rt->Clear(ColorF(0u, 0.f));
    if (kind == Alert)
        box({0, 0, w, h}, 0x080a10, .62f, 0);
    else
        glass(w, h, kind == Control);
}
void Canvas::glass(float width, float height, bool control) {
    // Reuse the device brush for the window and its scaled preview, including during live resize.
    auto& tint = surface->tint;
    if (!tint) {
        const D2D1_GRADIENT_STOP stops[] = {{0, ColorF(glassTop, .88f)}, {1, ColorF(glassBottom)}};
        com_ptr<ID2D1GradientStopCollection> collection;
        check_hresult(rt->CreateGradientStopCollection(stops, 2, collection.put()));
        check_hresult(rt->CreateLinearGradientBrush(LinearGradientBrushProperties({0, 0}, {1, 1}),
                                                    collection.get(), tint.put()));
    }
    tint->SetOpacity(control ? controlOpacity : tileOpacity);
    tint->SetEndPoint({width * .28f, height});
    rt->FillRoundedRectangle(RoundedRect(RectF(0, 0, width, height), glassRadius, glassRadius), tint.get());
}
// Read only the test window's own back buffer, before composition with the desktop.
static void dump(micula::Surface& s, const fs::path& file) {
    auto sz = s.target->GetPixelSize();
    if (sz.width <= 4 || !sz.height)
        throw std::runtime_error("invalid snapshot size");
    com_ptr<ID2D1Bitmap1> bmp;
    auto props = BitmapProperties1(D2D1_BITMAP_OPTIONS_CPU_READ | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
                                   s.target->GetPixelFormat());
    check_hresult(s.dc->CreateBitmap(sz, nullptr, 0, props, bmp.put()));
    check_hresult(bmp->CopyFromBitmap(nullptr, s.target, nullptr));
    D2D1_MAPPED_RECT map{};
    check_hresult(bmp->Map(D2D1_MAP_OPTIONS_READ, &map));
    auto alpha = [&](UINT x, UINT y) { return map.bits[y * map.pitch + 4 * x + 3]; };
    const auto edge = alpha(4, sz.height / 2);
    const bool transparent = alpha(0, 0) == 0 && alpha(sz.width - 1, 0) == 0 &&
                             alpha(0, sz.height - 1) == 0 && alpha(sz.width - 1, sz.height - 1) == 0;
    BITMAPINFOHEADER info{sizeof info, LONG(sz.width), -LONG(sz.height), 1, 32, BI_RGB};
    BITMAPFILEHEADER header{0x4d42, DWORD(54 + 4 * sz.width * sz.height), 0, 0, 54};
    std::ofstream output(file, std::ios::binary);
    output.write((char*)&header, sizeof header);
    output.write((char*)&info, sizeof info);
    for (UINT row = 0; row < sz.height; row++)
        output.write((char*)map.bits + map.pitch * row, sz.width * 4);
    bmp->Unmap();
    output.close();
    if (!output || !transparent || !edge || edge == 255)
        throw std::runtime_error("glass snapshot");
}
void Canvas::end() {
    auto drawn = rt->EndDraw();
    if (SUCCEEDED(drawn) && !snapshot.empty()) {
        dump(*surface, snapshot);
        snapshot.clear();
    }
    if (FAILED(drawn) || FAILED(surface->swap->Present(0, 0))) {
        auto window = surface->hwnd;
        discard();
        InvalidateRect(window, nullptr, FALSE);
    }
}
ID2D1Brush* Canvas::paint(Color c, float a) {
    brush->SetColor(ColorF(c, a));
    return brush.get();
}
void Canvas::box(Box b, Color c, float a, float r, bool line) {
    auto p = painter(*this, theme());
    if (line)
        p.StrokeRound(b.rect(), r, ColorF(c, a));
    else
        p.FillRound(b.rect(), r, ColorF(c, a));
}
void Canvas::label(Box b, const Str& s, float size, Color c, bool center, bool bold, int match, int count,
                   bool wrap) {
    if (b.w <= 0 || b.h <= 0 || s.empty())
        return;
    com_ptr<IDWriteTextFormat> f;
    check_hresult(write->CreateTextFormat(
        L"Microsoft YaHei UI", nullptr, bold ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_NORMAL,
        DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, size, L"zh-CN", f.put()));
    f->SetWordWrapping(wrap ? DWRITE_WORD_WRAPPING_WRAP : DWRITE_WORD_WRAPPING_NO_WRAP);
    f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    if (center)
        f->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
    if (!center && !wrap && s.size() * size > b.w) {
        const DWRITE_TRIMMING trimming{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
        com_ptr<IDWriteInlineObject> ellipsis;
        if (SUCCEEDED(write->CreateEllipsisTrimmingSign(f.get(), ellipsis.put())))
            f->SetTrimming(&trimming, ellipsis.get());
    }
    com_ptr<IDWriteTextLayout> l;
    check_hresult(write->CreateTextLayout(s.c_str(), UINT32(s.size()), f.get(), b.w, b.h, l.put()));
    com_ptr<ID2D1SolidColorBrush> cyan;
    if (match >= 0) {
        DWRITE_TEXT_RANGE range{UINT32(match), UINT32(count)};
        rt->CreateSolidColorBrush(ColorF(0x73f2ff), cyan.put());
        l->SetDrawingEffect(cyan.get(), range);
        l->SetFontWeight(DWRITE_FONT_WEIGHT_BOLD, range);
    }
    rt->DrawTextLayout({b.x, b.y}, l.get(), paint(c), D2D1_DRAW_TEXT_OPTIONS_CLIP);
}
void Canvas::action(Box b, Fn f, Str tip) {
    hits.push_back({b, f, tip});
}
void Canvas::magnifier(Box b) {
    auto p = painter(*this, theme());
    micula::Icon(micula::glyph::kSearch).Paint(p, b.rect(), ColorF(muted), p.font->icon);
}
void Canvas::button(Box b, const Str& s, Fn f, bool active, Color c, float size) {
    auto pal = theme();
    pal.textPrimary = ColorF(c);
    pal.accent = ColorF(accent);
    micula::Button btn(s, active ? micula::ButtonStyle::Accent : micula::ButtonStyle::Standard, f);
    using namespace micula::glyph;
    if (s == L"＋")
        btn.glyph = kAdd;
    if (s == L"×")
        btn.glyph = kClose;
    if (s == L"✓")
        btn.glyph = kCheck;
    if (s == L"▶")
        btn.glyph = kPlay;
    if (s == L"←")
        btn.glyph = kChevronLeft;
    if (!btn.glyph.empty())
        btn.label.clear();
    btn.rect = b.rect();
    btn.hoverT = b.has(mx, my) ? 1.f : 0.f;
    auto p = painter(*this, pal);
    if (size <= 12 || b.h < 24) {
        static micula::Fonts compact;
        compact.dw = p.font->dw;
        compact.body = p.font->caption;
        compact.icon = p.font->iconSmall;
        p.font = &compact;
    }
    btn.Paint(p);
    action(b, f);
}
void Canvas::toggle(Box b, bool on, Fn f) {
    auto pal = theme();
    pal.accent = ColorF(accent);
    micula::ToggleSwitch sw(L"", on, {});
    sw.rect = b.rect();
    sw.hoverT = b.has(mx, my) ? 1.f : 0.f;
    sw.Paint(painter(*this, pal));
    action(b, f);
}
void Canvas::image(Box b, HBITMAP bmp) {
    com_ptr<IWICBitmap> src;
    com_ptr<IWICFormatConverter> cv;
    com_ptr<ID2D1Bitmap> dst;
    if (bmp && SUCCEEDED(wic->CreateBitmapFromHBITMAP(bmp, nullptr, WICBitmapUseAlpha, src.put())) &&
        SUCCEEDED(wic->CreateFormatConverter(cv.put())) &&
        SUCCEEDED(cv->Initialize(src.get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr,
                                 0, WICBitmapPaletteTypeCustom)) &&
        SUCCEEDED(rt->CreateBitmapFromWicBitmap(cv.get(), dst.put())))
        rt->DrawBitmap(dst.get(), b.rect());
}
void Canvas::ring(float x, float y, float r, float ratio, Color c, float opacity) {
    auto pal = theme();
    pal.accent = ColorF(c, opacity);
    pal.controlStroke.a *= opacity;
    rt->FillEllipse(Ellipse({x, y}, r, r), paint(dark, .62f * opacity));
    auto& ring = surface->progress;
    ring.value = ratio;
    ring.rect = {x - r, y - r, x + r, y + r};
    ring.Paint(painter(*this, pal));
}
Str durationText(int n) {
    return std::format(L"{:02}:{:02}:{:02}", n / 3600, n / 60 % 60, n % 60);
}
Str dateText(int64_t ms, bool full) {
    time_t sec = ms / 1000;
    tm t{};
    localtime_s(&t, &sec);
    wchar_t s[48]{};
    wcsftime(s, 48, full ? L"%Y-%m-%d %H:%M:%S" : L"%H:%M:%S", &t);
    return s;
}
