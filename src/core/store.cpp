#include "store.h"
#include <windows.h>
#include <objbase.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Data.Json.h>
#include <fstream>
#include <set>
#include <cmath>
using namespace winrt::Windows::Data::Json;
using V = JsonValue;
using J = JsonObject;
static void require(bool ok) {
    if (!ok)
        throw std::runtime_error("Invalid DeskIsland data");
}
Str uid() {
    GUID g{};
    winrt::check_hresult(CoCreateGuid(&g));
    wchar_t buf[40];
    StringFromGUID2(g, buf, 40);
    return buf;
}
int snap(int x) {
    return int(std::round(x / 16.)) * 16;
}
void resizeTile(Kind k, Tile& t, int w, int h) {
    if (k == Todo) {
        t.w = std::clamp(snap(w), 160, 480);
        t.h = std::clamp(snap(h), minTileHeight, 480);
        return;
    }
    int step = k == Search ? 80 : k == Audio ? 48 : 16;
    int stepHeight = k == Audio ? 32 : 16;
    int minSteps = k == Search ? minSearchWidth / step : minTileHeight / stepHeight;
    int maxSteps = k == Search ? 8 : k == Audio ? 10 : 30;
    int n = std::clamp(int(std::round(double(w) / step)), minSteps, maxSteps);
    t.w = n * step;
    t.h = n * stepHeight;
}
void dragResize(Kind k, Tile& t, int dx, int dy) {
    // Keep the initial aspect ratio even when just the vertical distance changes.
    if ((k == Audio || k == Timer) && std::abs(dy) * t.w > std::abs(dx) * t.h)
        dx = int(std::round(double(dy) * t.w / t.h));
    resizeTile(k, t, t.w + dx, t.h + dy);
}
bool upgradeDefaultLayout(State& s) {
    // A manual move or resize records the physical monitor name, even on the primary screen.
    if (s.imported)
        return false;
    bool changed = false;
    auto& search = s.tiles[Search];
    if (search.monitor == L"primary" && search.x == 32 && search.y == 32 && search.w == 320 &&
        search.h == 64) {
        resizeTile(Search, search, minSearchWidth, 48);
        changed = true;
    }
    auto untouched = [](const Tile& t, int x, int y) {
        return t.monitor == L"primary" && t.x == x && t.y == y && t.w == 240 && t.h == 240;
    };
    auto& todo = s.tiles[Todo];
    if (untouched(todo, 32, 112)) {
        todo.h = minTileHeight;
        changed = true;
    }
    auto& timer = s.tiles[Timer];
    if (untouched(timer, 288, 288)) {
        timer.w = timer.h = minTileHeight;
        // Use the first free slot in the new row. Never move other tiles to make room.
        for (int x : {288, 544}) {
            auto occupied = [&](const Tile& t) {
                return &t != &timer && t.x < x + timer.w && x < t.x + t.w && t.y < 112 + timer.h &&
                       112 < t.y + t.h;
            };
            if (std::none_of(s.tiles.begin(), s.tiles.end(), occupied)) {
                timer.x = x;
                timer.y = 112;
                break;
            }
        }
        changed = true;
    }
    return changed;
}
static int64_t number(const J& j, const wchar_t* k, int64_t lo = 0, int64_t hi = 86400) {
    double d = j.GetNamedNumber(k);
    require(d >= double(lo) && d <= double(hi) && floor(d) == d);
    return int64_t(d);
}
static Str field(const J& j, const wchar_t* k) {
    auto v = j.GetNamedString(k);
    require(v.size() == wcslen(v.c_str()));
    return v.c_str();
}
State loadState(const fs::path& p, bool legacy) {
    require(fs::file_size(p) <= 8 * 1024 * 1024);
    std::ifstream f(p, std::ios::binary);
    require(f.good());
    std::string data((std::istreambuf_iterator<char>(f)), {});
    require(data.size() == fs::file_size(p));
    if (data.starts_with("\xef\xbb\xbf"))
        data.erase(0, 3);
    auto j = J::Parse(winrt::to_hstring(data));
    number(j, L"schemaVersion", 1, 2);
    State s;
    s.imported = legacy || j.GetNamedBoolean(L"imported");
    for (auto& t : s.tiles)
        t.enabled = false;
    std::set<int> seen;
    for (auto v : j.GetNamedArray(L"widgets")) {
        auto w = v.GetObject();
        Str type = field(w, L"typeId");
        int i = int(std::find(types, types + 4, type) - types);
        if (i == 4) {
            require(legacy);
            continue;
        }
        require(seen.insert(i).second);
        auto& t = s.tiles[i];
        t.enabled = !w.HasKey(L"enabled") || w.GetNamedBoolean(L"enabled");
        t.x = int(number(w, L"x", -1000000, 1000000));
        t.y = int(number(w, L"y", -1000000, 1000000));
        t.monitor = w.GetNamedString(L"monitorId", L"primary").c_str();
        int a = int(number(w, L"width", 160, 640)), b = int(number(w, L"height", 48, 480));
        resizeTile(Kind(i), t, a, b);
        require(a == t.w && (b == t.h || (legacy && i == Audio && (a == b || a * 4 == b * 5))));
        auto settings = w.GetNamedObject(L"settings");
        std::set<Str> ids;
        if (i == Todo)
            for (auto item : settings.GetNamedArray(L"items")) {
                auto x = item.GetObject();
                Task q{field(x, L"id"), field(x, L"text"), field(x, L"color")};
                if (x.GetNamedValue(L"remindAt").ValueType() != JsonValueType::Null) {
                    q.due = number(x, L"remindAt", 0, 253402300799000LL);
                    q.status = field(x, L"reminderState");
                } else
                    require(x.GetNamedValue(L"reminderState").ValueType() == JsonValueType::Null);
                require(valid(q) && ids.insert(q.id).second);
                s.tasks.push_back(q);
            }
        if (i == Timer) {
            s.seconds = int(number(settings, L"seconds"));
            for (auto item : settings.GetNamedArray(L"presets")) {
                auto x = item.GetObject();
                Preset r{field(x, L"id"), field(x, L"name"), int(number(x, L"seconds", 1))};
                require(!r.id.empty() && r.id.size() <= 64 && ids.insert(r.id).second &&
                        r.name.find_first_not_of(L" \t\r\n") != Str::npos && r.name.size() <= 40);
                s.presets.push_back(r);
            }
        }
    }
    require(legacy ? !seen.empty() : seen.size() == 4);
    return s;
}
void saveState(const fs::path& p, const State& s, bool backup) {
    J j;
    JsonArray widgets;
    j.SetNamedValue(L"schemaVersion", V::CreateNumberValue(2));
    j.SetNamedValue(L"imported", V::CreateBooleanValue(s.imported));
    for (int i = 0; i < 4; i++) {
        auto& t = s.tiles[i];
        J w, o;
        auto str = [&](const wchar_t* k, const Str& v) { w.SetNamedValue(k, V::CreateStringValue(v)); };
        auto num = [&](const wchar_t* k, int v) { w.SetNamedValue(k, V::CreateNumberValue(v)); };
        str(L"typeId", types[i]);
        str(L"id", types[i]);
        str(L"monitorId", t.monitor);
        str(L"variantId", L"standard");
        num(L"x", t.x);
        num(L"y", t.y);
        num(L"width", t.w);
        num(L"height", t.h);
        w.SetNamedValue(L"enabled", V::CreateBooleanValue(t.enabled));
        if (i == Todo) {
            JsonArray a;
            for (auto& q : s.tasks) {
                require(valid(q));
                J x;
                x.SetNamedValue(L"id", V::CreateStringValue(q.id));
                x.SetNamedValue(L"text", V::CreateStringValue(q.text));
                x.SetNamedValue(L"color", V::CreateStringValue(q.color));
                x.SetNamedValue(L"remindAt",
                                q.due < 0 ? V::CreateNullValue() : V::CreateNumberValue(double(q.due)));
                x.SetNamedValue(L"reminderState",
                                q.due < 0 ? V::CreateNullValue() : V::CreateStringValue(q.status));
                a.Append(x);
            }
            o.SetNamedValue(L"items", a);
        }
        if (i == Timer) {
            o.SetNamedValue(L"seconds", V::CreateNumberValue(s.seconds));
            JsonArray a;
            for (auto& r : s.presets) {
                J x;
                x.SetNamedValue(L"id", V::CreateStringValue(r.id));
                x.SetNamedValue(L"name", V::CreateStringValue(r.name));
                x.SetNamedValue(L"seconds", V::CreateNumberValue(r.seconds));
                a.Append(x);
            }
            o.SetNamedValue(L"presets", a);
        }
        w.SetNamedValue(L"settings", o);
        widgets.Append(w);
    }
    j.SetNamedValue(L"widgets", widgets);
    auto bytes = winrt::to_string(j.Stringify());
    require(bytes.size() <= 8 * 1024 * 1024);
    fs::create_directories(p.parent_path());
    // Keep staging on the same volume as data so replacement remains atomic.
    const auto staging = p.parent_path().parent_path() / L".tmp" / L"save";
    fs::create_directories(staging);
    const auto tmp = staging / (uid() + L".tmp");
    fs::path backupPath;
    try {
        std::ofstream f(tmp, std::ios::binary);
        f << bytes;
        f.close();
        require(f.good());
        if (backup && fs::exists(p)) {
            fs::path candidate = p.wstring() + L"." + uid() + L".bak";
            fs::copy_file(p, candidate);
            backupPath = std::move(candidate);
        }
        winrt::check_bool(
            MoveFileExW(tmp.c_str(), p.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH));
    } catch (...) {
        // Roll back only files created by this attempt. Preserve the original error and older backups.
        std::error_code ec;
        fs::remove(tmp, ec);
        if (!backupPath.empty() && fs::exists(p, ec))
            fs::remove(backupPath, ec);
        throw;
    }
}
