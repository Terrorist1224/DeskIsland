#include "app/controller.h"
#include <micula/window.h>

// A column can be interrupted mid-step. Keep its current displacement in row units, even across DPI changes.
float Window::WheelJump::offset(double now) const {
    float elapsed = float(now - start);
    if (!rows || elapsed >= micula::motion::kFast + micula::motion::kFaster)
        return 0;
    constexpr float overshoot = .085f;
    if (elapsed < micula::motion::kFast)
        return rows * (1 - (1 + overshoot) * micula::motion::Decel(elapsed / micula::motion::kFast));
    float t = (elapsed - micula::motion::kFast) / micula::motion::kFaster;
    return -rows * overshoot * (1 - micula::motion::InOut(t));
}
void Window::jumpWheel(int column, int delta) {
    if (!app->animated || app->locked)
        return;
    const double now = micula::MonotonicSeconds();
    auto& jump = jumps[column];
    jump = {now, std::clamp(jump.offset(now) + delta, -2.f, 2.f)};
}
void Window::animateTimer(bool active) {
    if (!hwnd || active == framePending)
        return;
    if (active)
        framePending = SetTimer(hwnd, 7, 15, nullptr) != 0;
    else {
        KillTimer(hwnd, 7);
        framePending = false;
    }
}

void Window::runTimer(int seconds, Str title) {
    if (!seconds)
        return;
    reset();
    app->clock.start(seconds, GetTickCount64(), title);
    app->schedule();
    redraw();
}
void Window::savePreset() {
    auto s = app->state;
    Str text = value();
    if (!draft || text.find_first_not_of(L" \r\n\t") == Str::npos) {
        error = L"填写名称和时长";
        SetTimer(hwnd, 5, 1800, nullptr);
        return;
    }
    s.presets.push_back({uid(), text, draft});
    if (app->commit(s)) {
        reset();
        page = 1;
    }
}
void Window::countdown() {
    auto& c = app->clock;
    float k = w / 240;
    if (c.phase != Countdown::Ready) {
        auto left = c.remaining(GetTickCount64());
        bool ended = c.phase == Countdown::Ended;
        auto tint = palette[c.color];
        // The alert covers the tile at expiry. Finish the transition before the deadline.
        bool running = c.phase == Countdown::Running && app->animated && !app->locked;
        animateTimer(running && left <= 30000 && left > 0);
        if (!ended) {
            float visibility = app->animated ? micula::motion::InOut(float(left) / 320.f) : 1.f;
            float radius = 81 * k * (.88f + .12f * visibility);
            ring(w / 2, 98 * k, radius, float(left) / (1000 * c.duration), tint, visibility);
        }
        if (!c.name.empty() || ended) {
            auto title = c.name.empty() ? L"倒计时" : c.name;
            float span = ended ? w - 22 : 130 * k;
            float size = ended ? 24 * k : 16 * k;
            float width = std::max(span, float(title.size()) * size);
            Box clip{(w - span) / 2, ended ? 48 * k : 55 * k, span, 42 * k};
            rt->PushAxisAlignedClip(clip.rect(), D2D1_ANTIALIAS_MODE_ALIASED);
            label({clip.x - scroll, clip.y, width, clip.h}, title, size, tint, true, true);
            rt->PopAxisAlignedClip();
            action(clip, [] {}, title);
        }
        label({0,
               (ended            ? 98
                : c.name.empty() ? 76
                                 : 91) *
                   k,
               w, 44 * k},
              ended ? L"结束" : durationText(int((left + 999) / 1000)), ended ? 18 * k : 25 * k, ink, true,
              true);
        if (ended)
            button(
                {w / 2 - 24, h - 43, 48, 32}, L"✓",
                [this] {
                    auto s = app->state;
                    s.seconds = 0;
                    if (app->commit(s)) {
                        app->clock = {};
                        reset();
                    }
                },
                true);
        else {
            button(
                {w / 2 - 53 * k, 193 * k, 48 * k, 35 * k}, c.phase == Countdown::Paused ? L"继续" : L"暂停",
                [this] {
                    app->tick();
                    if (app->clock.phase != Countdown::Ended)
                        app->clock.toggle(GetTickCount64());
                    app->schedule();
                },
                false, ink, 14 * k);
            button(
                {w / 2 + 5 * k, 193 * k, 48 * k, 35 * k}, L"取消",
                [this] {
                    auto s = app->state;
                    s.seconds = app->clock.duration;
                    if (app->commit(s)) {
                        app->clock = {};
                        app->schedule();
                        reset();
                    }
                },
                false, ink, 14 * k);
        }
        return;
    }
    if (page) {
        button({10, 7, 30, 25}, L"←", [this] {
            bool add = page == 2;
            reset();
            if (add)
                page = 1;
        });
        label({41, 6, w - 82, 26}, page == 1 ? L"预设" : L"新增预设", 13, ink, true, true);
    } else {
        label({14, 7, w - 66, 28}, L"倒计时", 14, ink, false, true);
        button({w - 42, 7, 32, 26}, L"⋮", [this] {
            page = 1;
            scroll = 0;
        });
    }
    if (page == 1) {
        jumps = {};
        animateTimer(false);
        button({w - 40, 7, 30, 25}, L"＋", [this] {
            page = 2;
            draft = app->state.seconds;
            layout();
            focusInput();
        });
        auto& list = app->state.presets;
        int n = int(list.size()), rows = int((h - 40) / 48);
        scroll = std::clamp(scroll, 0, std::max(0, n - rows));
        if (!n)
            label({0, 36, w, h - 54}, L"暂无预设", 13, muted, true);
        for (int i = scroll; i < std::min(n, scroll + rows); i++) {
            auto& r = list[i];
            float y = 38 + (i - scroll) * 48.f;
            label({12, y, w - 80, 21}, r.name, 13);
            label({12, y + 20, w - 78, 19}, durationText(r.seconds), 12, muted);
            button({w - 64, y + 5, 26, 29}, L"▶", [this, r] { runTimer(r.seconds, r.name); });
            button({w - 35, y + 5, 26, 29}, L"×", [this, i] {
                auto s = app->state;
                if (i < int(s.presets.size())) {
                    s.presets.erase(s.presets.begin() + i);
                    app->commit(s);
                }
            });
        }
        return;
    }
    int seconds = page == 2 ? draft : app->state.seconds;
    float top = page == 2 ? 61.f : 36.f, step = (h - 44 - top) / 3;
    box({10, top + step, w - 20, step}, ink, .09f);
    const double now = micula::MonotonicSeconds();
    bool moving = false;
    for (int col = 0; col < 3; col++) {
        float shift = app->animated && !app->locked ? jumps[col].offset(now) : 0.f;
        moving |= shift != 0;
        Box strip{col * w / 3, top, w / 3, step * 3};
        rt->PushAxisAlignedClip(strip.rect(), D2D1_ANTIALIAS_MODE_ALIASED);
        int first = int(std::floor(-shift)) - 1;
        for (int d = first; d <= first + 3; ++d) {
            float row = d + shift;
            if (std::abs(row) >= 2)
                continue;
            int val = timeWheelValue(seconds, col, d);
            float focus = std::max(0.f, 1.f - std::abs(row));
            Box b{strip.x, top + (row + 1) * step, strip.w, step};
            label(b, std::format(L"{:02}", val), std::min(step * .8f, (18 + 8 * focus) * k),
                  focus > .5f ? ink : muted, true, focus > .5f);
        }
        rt->PopAxisAlignedClip();
        // Keep the click targets fixed while the digits slide through them.
        for (int d : {-1, 1}) {
            Box b{strip.x, top + (d + 1) * step, strip.w, step};
            action(b, [this, d, b] { wheel(d, b.x + 5, b.y); });
        }
        if (col)
            label({col * w / 3 - 6, top + step, 12, step}, L":", 16 * k, ink, true);
    }
    animateTimer(moving);
    button(
        {w * .24f, h - 39, w * .52f, 30}, page == 2 ? L"保存" : L"开始",
        [this] {
            if (page == 2)
                savePreset();
            else
                runTimer(app->state.seconds);
        },
        seconds > 0);
}
