#include "core/store.h"
#include "features/audio/model.h"
#include "features/search/model.h"
#include <winrt/base.h>
#include <iostream>
#include <fstream>
#define CHECK(x)                                                                                           \
    do {                                                                                                   \
        if (!(x)) {                                                                                        \
            std::cerr << "failed at " << __LINE__ << "\n";                                                 \
            return 1;                                                                                      \
        }                                                                                                  \
    } while (false)
template <class F> bool rejects(F f) {
    try {
        f();
        return false;
    } catch (...) {
        return true;
    }
}
int wmain(int argc, wchar_t** argv) {
    winrt::init_apartment();
    if (argc < 2)
        return 2;
    Str test = argv[1];
    try {
        if (test == L"legacy" && argc == 3) {
            auto s = loadState(argv[2], true);
            CHECK(s.imported);
            for (auto& t : s.tiles)
                std::cout << t.enabled << " " << t.w << "x" << t.h << "\n";
        } else if (test == L"store") {
            auto root = fs::absolute(argv[0]).parent_path() / L".tmp" / uid();
            auto path = root / L"data" / L"test.json";
            State a;
            a.tasks = {{L"1", L"测试事项", L"blue", 1893456000000, L"pending"}, {L"2", L"无提醒"}};
            a.seconds = 86400;
            a.presets = {{L"id", L"测验", 59}};
            saveState(path, a);
            CHECK(fs::is_empty(root / L".tmp" / L"save"));
            CHECK(fs::remove(root / L".tmp" / L"save"));
            CHECK(fs::remove(root / L".tmp"));
            auto b = loadState(path);
            CHECK(b.tasks[0].due == 1893456000000 && b.tasks[1].due == -1 && b.seconds == 86400 &&
                  b.presets[0].name == L"测验");
            auto old = loadState(path, true);
            CHECK(old.imported);
            saveState(path, old, true);
            CHECK(loadState(path).imported);
            CHECK(fs::is_empty(root / L".tmp" / L"save"));
            // Simulate a reader that denies replacement of the current file.
            HANDLE locked = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                                        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
            CHECK(locked != INVALID_HANDLE_VALUE);
            bool rejected = rejects([&] { saveState(path, a); }) && rejects([&] { saveState(path, a, true); });
            CloseHandle(locked);
            CHECK(rejected && loadState(path).imported);
            CHECK(fs::is_empty(root / L".tmp" / L"save"));
            CHECK(std::distance(fs::directory_iterator(path.parent_path()), fs::directory_iterator{}) == 2);
            {
                std::ofstream f(path);
                f << R"({"schemaVersion":2,"widgets":[{"typeId":"weather"},{"typeId":"desktop-search","width":240,"height":48,"x":-32,"y":48,"settings":{}}]})";
            }
            auto imported = loadState(path, true);
            CHECK(!imported.tiles[1].enabled && imported.tiles[0].x == -32);
            CHECK(rejects([&] { loadState(path); }));
            {
                std::ofstream f(path);
                f << "{";
            }
            CHECK(rejects([&] { loadState(path); }));
            CHECK(fs::file_size(path) == 1);
            auto t = a.tiles[0];
            resizeTile(Search, t, 239, 0);
            CHECK(t.w == 240 && t.h == 48);
            resizeTile(Audio, t, 470, 0);
            CHECK(t.w == 480 && t.h == 320);
            resizeTile(Todo, t, 144, 389);
            CHECK(t.w == 160 && t.h == 384);
            CHECK(snap(-31) == -32);
        } else if (test == L"layout") {
            State s;
            CHECK(!upgradeDefaultLayout(s));
            for (Kind k : {Todo, Audio, Timer}) {
                auto tile = s.tiles[k];
                CHECK(tile.h == 160 && tile.y == 112);
                dragResize(k, tile, 0, 160);
                CHECK(tile.h == 320);
                dragResize(k, tile, 0, -500);
                CHECK(tile.h == 160);
                if (k == Audio)
                    CHECK(tile.w == 240);
                if (k == Timer)
                    CHECK(tile.w == 160);
            }
            s.tiles[Todo] = {32, 112, 240, 240, false};
            s.tiles[Timer] = {288, 288, 240, 240};
            auto imported = s;
            imported.imported = true;
            CHECK(!upgradeDefaultLayout(imported) && imported.tiles[Timer].h == 240);
            auto custom = s;
            custom.tiles[Todo].monitor = L"display";
            custom.tiles[Timer].x = 304;
            CHECK(!upgradeDefaultLayout(custom) && custom.tiles[Todo].h == 240);
            custom = s;
            custom.tiles[Audio] = {256, 592, 240, 160, true, L"display"};
            CHECK(upgradeDefaultLayout(custom));
            CHECK(custom.tiles[Timer].x == 288 && custom.tiles[Timer].y == 112);
            CHECK(custom.tiles[Audio].x == 256 && custom.tiles[Audio].y == 592);
            custom = s;
            custom.tiles[Audio] = {288, 112, 480, 320, true, L"display"};
            CHECK(upgradeDefaultLayout(custom));
            CHECK(custom.tiles[Timer].x == 288 && custom.tiles[Timer].y == 288);
            CHECK(custom.tiles[Audio].w == 480 && custom.tiles[Audio].h == 320);
            custom = s;
            custom.tiles[Timer].monitor = L"display";
            CHECK(upgradeDefaultLayout(custom));
            CHECK(custom.tiles[Timer].h == 240 && custom.tiles[Timer].y == 288);
            CHECK(upgradeDefaultLayout(s));
            CHECK(!s.tiles[Todo].enabled && s.tiles[Todo].h == 160 && s.tiles[Timer].x == 544);
            CHECK(!upgradeDefaultLayout(s));
        } else if (test == L"todo") {
            std::vector<Task> a{{L"a", L"事项", L"blue", 5000, L"pending"},
                                {L"b", L"过期", L"pink", 100, L"pending"}};
            CHECK(valid(a[0]) && nextTask(a) == 100);
            CHECK(reorder(a, 1, 0));
            CHECK(!reorder(a, 2, 0));
            CHECK(checkTasks(a, 5000, true).size() == 1);
            CHECK(a[0].status == L"missed" && a[1].status == L"notified");
            CHECK(checkTasks(a, 5000, true).empty());
            a[0].status = L"pending";
            CHECK(checkTasks(a, 100, false).empty());
            a[1].color = L"bad";
            CHECK(!valid(a[1]));
        } else if (test == L"clock") {
            Countdown c;
            c.start(0, 0);
            CHECK(c.phase == Countdown::Ready);
            CHECK(adjust(86399, 0, 1) == 86400);
            CHECK(timeWheelValue(0, 1, -1) == 59 && timeWheelValue(0, 1, 1) == 1);
            CHECK(adjust(0, 1, -1) == 59 * 60);
            CHECK(adjust(59 * 60 + 5, 1, 1) == 5);
            CHECK(adjust(60, 2, -1) == 119 && adjust(119, 2, 1) == 60);
            CHECK(adjust(0, 0, -1) == 86400 && adjust(86400, 0, 1) == 0);
            CHECK(adjust(86400, 1, -1) == 59 * 60 && adjust(86400, 2, 1) == 1);
            c.start(10, 100, L"test");
            c.toggle(5100);
            CHECK(c.remaining(50000) == 5000);
            c.toggle(80000);
            CHECK(!c.expire(84999));
            CHECK(c.expire(90000));
            CHECK(!c.expire(90001));
        } else if (test == L"search") {
            std::vector<Entry> entries{{L"测试Aa", L"x"}, {L"普通", L"y"}};
            CHECK(filter(entries, L"").empty());
            CHECK(filter(entries, L"aa").at(0).match == 2);
            CHECK(filter(entries, L"测").size() == 1);
            for (int i = 0; i < 10000; i++)
                entries.push_back({L"ABC", L"z"});
            CHECK(filter(entries, L"abc").size() == 10000);
        } else if (test == L"audio") {
            std::array<Str, 3> old{L"x", L"y", L"z"}, now = old;
            CHECK(!setRoles(old, L"a", [&](int i, Str id) {
                if (i == 2)
                    return false;
                now[i] = id;
                return true;
            }));
            CHECK(now == old);
            CHECK(setRoles(old, L"a", [&](int i, Str id) {
                now[i] = id;
                return true;
            }));
            CHECK(now[2] == L"a");
        } else
            return 2;
    } catch (...) {
        return 3;
    }
    winrt::uninit_apartment();
    return 0;
}
