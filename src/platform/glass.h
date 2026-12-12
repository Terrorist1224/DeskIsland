#pragma once
#include <windows.h>
#include <memory>

struct IDXGISwapChain1;
struct GlassHost;

// The WinRT desktop compositor lives on the same STA as the Win32 message pump.
void initGlass();
void shutdownGlass();
std::shared_ptr<GlassHost> createGlass(HWND hwnd);
bool bindGlass(GlassHost& host, IDXGISwapChain1* swap);
void resizeGlass(GlassHost& host, float width, float height, float radius);
