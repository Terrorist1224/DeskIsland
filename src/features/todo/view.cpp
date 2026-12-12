#include "app/controller.h"
void Window::saveTodo() {
    Task t{uid(), value(), colors[color]};
    if (remind) {
        SYSTEMTIME d{}, tm{};
        DateTime_GetSystemtime(date, &d);
        DateTime_GetSystemtime(time, &tm);
        std::tm local{};
        local.tm_year = d.wYear - 1900;
        local.tm_mon = d.wMonth - 1;
        local.tm_mday = d.wDay;
        local.tm_hour = tm.wHour;
        local.tm_min = tm.wMinute;
        local.tm_sec = tm.wSecond;
        local.tm_isdst = -1;
        t.due = _mktime64(&local) * 1000;
        t.status = L"pending";
    }
    if (!valid(t) || (remind && t.due <= wall())) {
        error = !valid(t) ? L"请输入有效事项" : L"请选择未来时间";
        SetTimer(hwnd, 5, 2200, nullptr);
        return;
    }
    auto next = app->state;
    next.tasks.push_back(t);
    if (app->commit(next)) {
        reset();
        scroll = std::max(0, int(next.tasks.size()) - int((h - 46) / 46));
    }
}
void Window::todo() {
    if (page) {
        for (int i = 0; i < 5; i++) {
            Box b{10.f + i * (w - 56) / 5, 38, (w - 56) / 5 - 4, 20};
            box(b, palette[i], 1, 6);
            if (i == color)
                label(b, L"✓", 13, dark, true);
            action(b, [this, i] { color = i; });
        }
        button(
            {w - 45, 35, 36, 27}, L"闹钟",
            [this] {
                remind = !remind;
                if (!remind)
                    clearPickers();
                layout();
            },
            remind, ink, 12);
        if (remind)
            box({9, 62, w - 18, 56}, palette[0], 1, 6);
        button({10, h - 36, w / 2 - 14, 28}, L"取消", [this] { reset(); });
        button({w / 2 + 4, h - 36, w / 2 - 14, 28}, L"保存", [this] { saveTodo(); }, true);
        return;
    }
    auto& items = app->state.tasks;
    int n = int(items.size()), rows = std::max(1, int((h - 46) / 46));
    scroll = std::clamp(scroll, 0, std::max(0, n - rows));
    if (!n)
        label({0, 0, w, h - 42}, L"暂无待办", 13, muted, true);
    int target = drag >= 0 && moved ? std::clamp(scroll + int((my - 8) / 46), 0, n - 1) : -1;
    for (int i = scroll; i < std::min(n, scroll + rows); i++) {
        auto& t = items[i];
        float y = 8 + 46.f * (i - scroll);
        Box b{9, y, w - 18, 41};
        box(b, palette[colorIndex(t.color)], i == drag && moved ? .52f : 1, 9);
        if (i == target)
            box({9, y, w - 18, 3}, accent);
        bool confirm = choice == i;
        label({17, y, w - 34, t.due < 0 || confirm ? 41.f : 23.f}, confirm ? L"完成待办" : t.text, 13, dark,
              false, false, -1, 0, t.due < 0);
        if (t.due >= 0 && !confirm)
            label({17, y + 21, w - 34, 18},
                  (t.status == L"notified" ? L"已提醒  "
                   : t.status == L"missed" ? L"已过期  "
                                           : L"") +
                      dateText(t.due),
                  11, 0x474747);
        action(b, [this, i] { choice = i; }, t.text);
    }
    if (choice >= 0 && choice < n) {
        button(
            {10, h - 36, w / 2 - 14, 28}, L"是",
            [this] {
                auto s = app->state;
                if (choice >= 0 && choice < int(s.tasks.size())) {
                    s.tasks.erase(s.tasks.begin() + choice);
                    app->commit(s);
                }
                choice = -1;
            },
            false, palette[1]);
        button({w / 2 + 4, h - 36, w / 2 - 14, 28}, L"否", [this] { choice = -1; }, false, palette[4]);
    } else {
        label({14, h - 39, w - 60, 32}, L"待办", 14, ink, false, true);
        button(
            {w - 43, h - 38, 33, 30}, L"＋",
            [this] {
                page = 1;
                layout();
                focusInput();
            },
            false, ink, 17);
    }
}
