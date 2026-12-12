#include "glass.h"
#include <dwmapi.h>
#include <dxgi1_2.h>
#include <DispatcherQueue.h>
#include <windows.ui.composition.interop.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Numerics.h>
#include <winrt/Windows.System.h>
#include <winrt/Windows.UI.Composition.h>
#include <winrt/Windows.UI.Composition.Desktop.h>

using namespace winrt;
namespace comp = winrt::Windows::UI::Composition;
namespace abi = ABI::Windows::UI::Composition;
namespace sys = winrt::Windows::System;

static sys::DispatcherQueueController queue{nullptr};
static comp::Compositor compositor{nullptr};
struct GlassHost {
    comp::Desktop::DesktopWindowTarget target{nullptr};
    comp::SpriteVisual content{nullptr};
    comp::SpriteVisual backdrop{nullptr};
    comp::CompositionRoundedRectangleGeometry corners{nullptr};
    ~GlassHost() {
        if (target) {
            try {
                target.Root(nullptr);
                target.Close();
            } catch (const hresult_error&) {
            }
        }
    }
};

void initGlass() {
    try {
        if (!sys::DispatcherQueue::GetForCurrentThread()) {
            DispatcherQueueOptions opts{sizeof(DispatcherQueueOptions), DQTYPE_THREAD_CURRENT,
                                        DQTAT_COM_STA};
            check_hresult(CreateDispatcherQueueController(
                opts,
                reinterpret_cast<ABI::Windows::System::IDispatcherQueueController**>(put_abi(queue))));
        }
        compositor = comp::Compositor();
    } catch (const hresult_error&) {
        // The regular DirectComposition path still supports alpha without background blur.
    }
}
void shutdownGlass() {
    compositor = nullptr;
    queue = nullptr;
}

std::shared_ptr<GlassHost> createGlass(HWND hwnd) {
    if (!compositor)
        return {};
    BOOL enable = TRUE;
    if (FAILED(DwmSetWindowAttribute(hwnd, DWMWA_USE_HOSTBACKDROPBRUSH, &enable, sizeof enable)))
        return {};
    try {
        auto host = std::make_shared<GlassHost>();
        host->backdrop = compositor.CreateSpriteVisual();
        host->backdrop.Brush(compositor.CreateHostBackdropBrush());
        host->corners = compositor.CreateRoundedRectangleGeometry();
        host->content = compositor.CreateSpriteVisual();
        auto root = compositor.CreateContainerVisual();
        root.Clip(compositor.CreateGeometricClip(host->corners));
        root.Children().InsertAtBottom(host->backdrop);
        root.Children().InsertAtTop(host->content);
        auto interop = compositor.as<abi::Desktop::ICompositorDesktopInterop>();
        check_hresult(interop->CreateDesktopWindowTarget(
            hwnd, FALSE, reinterpret_cast<abi::Desktop::IDesktopWindowTarget**>(put_abi(host->target))));
        host->target.Root(root);
        return host;
    } catch (const hresult_error&) {
        enable = FALSE;
        DwmSetWindowAttribute(hwnd, DWMWA_USE_HOSTBACKDROPBRUSH, &enable, sizeof enable);
        return {};
    }
}
bool bindGlass(GlassHost& host, IDXGISwapChain1* swap) try {
    comp::ICompositionSurface surface{nullptr};
    check_hresult(compositor.as<abi::ICompositorInterop>()->CreateCompositionSurfaceForSwapChain(
        swap, reinterpret_cast<abi::ICompositionSurface**>(put_abi(surface))));
    auto brush = compositor.CreateSurfaceBrush(surface);
    brush.Stretch(comp::CompositionStretch::Fill);
    host.content.Brush(brush);
    return true;
} catch (const hresult_error&) {
    return false;
}
void resizeGlass(GlassHost& host, float width, float height, float radius) {
    // Composition visuals use physical pixels. The foreground draws in DIPs.
    host.corners.Size({width, height});
    host.corners.CornerRadius({radius, radius});
    host.content.Size({width, height});
    host.backdrop.Size({width, height});
}
