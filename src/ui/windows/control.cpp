#include "app/controller.h"
void Window::control() {
    label({22, 0, 50, 54}, L"桌屿", 18, ink, false, true);
    label({72, 2, 180, 54}, L"DeskIsland", 13, muted);
    box({0, 54, w, 1}, ink, .1f, 0);
    box({160, 54, 1, h - 54}, ink, .1f, 0);
    button({w - 94, 10, 36, 32}, L"−", [this] { ShowWindow(hwnd, SW_MINIMIZE); });
    button({w - 51, 10, 36, 32}, L"×", [this] { dismiss(); }, false, ink, 18);
    label({26, 76, 120, 26}, L"磁贴分类", 12, muted);
    for (int i = 0; i < 4; i++) {
        float y = 113 + i * 47.f;
        Box row{14, y, 132, 41};
        bool on = app->state.tiles[i].enabled;
        if (i == page || row.has(mx, my))
            box(row, ink, i == page ? .11f : .05f, 10);
        label({26, y, 82, 41}, titles[i], 14, ink, false, page == i);
        action(row, [this, i] { page = i; });
        toggle({94, y + 2, 45, 36}, on, [this, i, on] {
            if (app->editing)
                app->editMode(false);
            State next = app->state;
            next.tiles[i].enabled = !on;
            if (app->commit(next)) {
                page = i;
                app->sync();
            }
        });
    }
    button({14, h - 64, 132, 40}, L"设置", [this] { page = 4; }, page == 4);
    label({194, 80, w - 355, 40}, page == 4 ? L"设置" : titles[page], 25, ink, false, true);
    button(
        {w - 145, 81, 110, 36}, app->editing ? L"完成编辑" : L"编辑桌面",
        [this] { app->editMode(!app->editing); }, app->editing);
    if (page == 4) {
        bool enabled = autoRun();
        box({194, 147, w - 228, 150}, ink, .06f, 12);
        label({214, 160, w - 405, 43}, L"登录 Windows 时自动启动", 15);
        if (app->development && !enabled)
            label({w - 185, 162, 128, 38}, L"安装版可用", 13, muted, true);
        else
            button(
                {w - 185, 162, 128, 38}, enabled ? L"已开启" : L"已关闭",
                [this, enabled] {
                    if (!app->probing)
                        startup(!enabled);
                },
                enabled);
        label({214, 230, w - 405, 43}, L"旧版数据 · 一次性导入", 15);
        if (!app->state.imported && !app->editing)
            button({w - 185, 232, 128, 38}, L"选择配置文件", [this] {
                if (!app->probing)
                    app->importFile();
            });
        else
            label({w - 185, 232, 128, 38}, app->state.imported ? L"已导入" : L"请先完成编辑", 13, muted,
                  true);
        return;
    }
    float width = std::min(400.f, w - 222), height = std::min(316.f, h - 258);
    box({194, 145, width, height}, ink, .045f, 16);
    box({194, 145, width, height}, ink, .14f, 16, true);
    Window sample;
    sample.app = app;
    sample.kind = Kind(page);
    sample.surface = surface;
    sample.rt = rt;
    sample.brush = brush;
    const auto& tile = app->state.tiles[page];
    sample.w = float(tile.w);
    sample.h = float(tile.h);
    float factor = std::min({1.f, (width - 24) / sample.w, (height - 38) / sample.h});
    rt->SetTransform(D2D1::Matrix3x2F::Scale(factor, factor) *
                     D2D1::Matrix3x2F::Translation(194 + (width - sample.w * factor) / 2,
                                                   145 + (height - sample.h * factor) / 2 - 8));
    glass(sample.w, sample.h, false);
    sample.box({0, 0, sample.w, sample.h}, ink, rimOpacity, glassRadius, true);
    if (page == Search) {
        sample.magnifier({16, sample.h / 2 - 10, 20, 20});
        sample.label({47, 0, sample.w - 60, sample.h}, L"搜索桌面", 16, muted);
    }
    if (page == Todo)
        sample.todo();
    if (page == Audio)
        sample.audio();
    if (page == Timer)
        sample.countdown();
    rt->SetTransform(D2D1::Matrix3x2F::Identity());
    label({194, 145 + height - 30, width, 22}, L"磁贴预览", 12, muted, true);
    static constexpr LPCWSTR info[] = {
        L"输入名称筛选个人和公共桌面上的项目。单击打开，按 Esc 或点击外部收起。",
        L"点击磁贴右下角 ＋ 添加事项，拖动调整顺序。仅在程序运行且磁贴开启时提醒，错过不补弹。",
        L"选择输入或输出设备，同时更改系统默认和通信默认设备。应用单独指定的设备保持不变。",
        L"滚轮选择时分秒，右上角管理预设。休眠和锁屏期间继续计时，退出程序或关闭磁贴会取消计时。"};
    label({194, 149 + height, w - 232, 56},
          app->editing ? L"拖动磁贴移动，拖动右下角缩放。按 Esc 或点击完成编辑退出。" : info[page], 14,
          muted, false, false, -1, 0, true);
    if (page == Todo)
        button({194, 209 + height, 115, 35}, L"全屏预览", [this] { app->showAlert(true); });
}
void Window::alert() {
    box({0, 0, w, h}, dark, .44f, 0);
    label({0, h * .10f, w, 92}, dateText(wall(), false), 66, ink, true, true);
    label({0, h * .1f + 94, w, 36}, app->preview ? L"提醒预览" : L"到期提醒", 20, muted, true);
    int n = int(app->notices.size()), rows = std::max(1, int((h * .78f - 210) / 72));
    scroll = std::clamp(scroll, 0, std::max(0, n - rows));
    float width = std::min(620.f, w - 60);
    for (int i = scroll; i < std::min(n, scroll + rows); i++) {
        auto& t = app->notices[i];
        Box b{(w - width) / 2, h * .1f + 155 + 72 * (i - scroll), width, 62};
        box(b, palette[colorIndex(t.color)], .96f, 14);
        label({b.x + 14, b.y, b.w - 28, b.h}, t.text, 19, dark, true, true, -1, 0, true);
    }
    button({w / 2 - 68, h - 94, 136, 46}, L"关闭", [this] { dismiss(); });
}
