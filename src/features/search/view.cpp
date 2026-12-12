#include "app/controller.h"
void Window::query() {
    error.clear();
    scroll = 0;
    auto q = value();
    if (q.empty()) {
        app->index.close();
        app->results.clear();
        page = 0;
    } else if (!page) {
        page = 1;
        iconSize = desktopIconSize();
        app->index.open(app->win[Host].hwnd, searchMsg, int(iconSize * scale));
    }
    refreshResults();
}
void Window::refreshResults() {
    app->results = app->index.find(value());
    position(*this);
    redraw();
}
void Window::search() {
    float header = float(app->state.tiles[Search].h);
    magnifier({11, header / 2 - 10, 20, 20});
    if (!page)
        return;
    auto& items = app->results;
    int cols = columns(), n = int(items.size());
    if (!n)
        label({0, header, w, 36}, L"该内容不存在", 13, muted, true);
    scroll = std::min(scroll, std::max(0, (n + cols - 1) / cols - 3));
    constexpr float gridInset = 7.f, cellInset = 3.f;
    float cw = (w - 2 * gridInset) / cols;
    int len = int(value().size());
    for (int i = 0; i < 3 * cols && i + scroll * cols < n; i++) {
        auto& e = items[i + scroll * cols];
        float x = gridInset + i % cols * cw, y = header + cellInset + i / cols * (iconSize + 38);
        Box b{x + cellInset, y, cw - 2 * cellInset, iconSize + 35.f};
        if (b.has(mx, my))
            box(b, ink, .14f);
        auto icon = app->index.icon(e.path);
        if (icon)
            image({x + (cw - iconSize) / 2, y + 4, float(iconSize), float(iconSize)}, icon.get());
        label({b.x + 3, y + iconSize + 6, b.w - 6, 25}, e.name, 12, ink, true, false, e.match, len);
        action(
            b,
            [this, path = e.path] {
                if (app->probing)
                    return;
                app->opening = true;
                bool ok = launchItem(hwnd, path);
                app->opening = false;
                if (ok)
                    setValue(L"");
                else {
                    error = L"无法打开项目";
                    position(*this);
                }
            },
            e.name + L"\n" + e.path);
    }
    if (!error.empty())
        label({0, h - 28, w, 25}, error, 12, palette[4], true);
}
