#include "app/controller.h"
void Window::chooseDevice(int i) {
    int f = page - 1;
    if (f < 0 || i < 0 || i >= int(app->devices[f].list.size()))
        return;
    Str id = app->devices[f].list[i].id;
    page = scroll = 0;
    choice = -1;
    bool ok = !app->probing && selectAudio(f, id);
    app->readDevices();
    if (!ok) {
        error = L"切换失败，已读取实际设备";
        SetTimer(hwnd, 5, 3500, nullptr);
    }
    redraw();
}
void Window::audio() {
    float k = w / 240;
    label({14 * k, 7 * k, w - 28 * k, 30 * k}, L"多媒体", 14 * k, ink, false, true);
    for (int i = 0; i < 2; i++) {
        auto& d = app->devices[i];
        Str current = L"无可用设备";
        for (auto& e : d.list)
            if (e.id == d.selected)
                current = e.label;
        float y = (44 + 53 * i) * k;
        label({14 * k, y, 38 * k, 40 * k}, i ? L"输入" : L"输出", 14 * k, muted);
        Box b{54 * k, y, w - 68 * k, 40 * k};
        box(b, ink, b.has(mx, my) ? .16f : .07f, 10);
        box(b, ink, .16f, 10, true);
        label({b.x + 9 * k, y, b.w - 36 * k, b.h}, current, 13 * k);
        label({w - 39 * k, y, 20 * k, b.h}, L"⌄", 16 * k, muted, true);
        action(
            b,
            [this, i] {
                page = i + 1;
                scroll = 0;
                choice = -1;
            },
            current);
    }
    if (!page)
        return;
    hits.clear();
    auto& list = app->devices[page - 1].list;
    box({6, 6, w - 12, h - 12}, 0x23252b, .99f, 15);
    label({16, 9, w - 62, 28}, page == 1 ? L"输出设备" : L"输入设备", 14, muted);
    button({w - 40, 9, 28, 26}, L"×", [this] { reset(); });
    int rows = int((h - 48) / 34);
    scroll = std::min(scroll, std::max(0, int(list.size()) - rows));
    if (list.empty())
        label({0, 40, w, h - 60}, L"无可用设备", 14, muted, true);
    for (int row = 0; row < rows && scroll + row < int(list.size()); row++) {
        int i = row + scroll;
        auto& e = list[i];
        button(
            {12, 40 + 34.f * row, w - 24, 31}, e.label, [this, i] { chooseDevice(i); },
            i == choice || (choice < 0 && e.id == app->devices[page - 1].selected), ink, 12);
        hits.back().tip = e.label;
    }
}
