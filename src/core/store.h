#pragma once
#include "features/todo/model.h"
#include "features/countdown/model.h"
#include <filesystem>
#include <array>
namespace fs = std::filesystem;
using Str = std::wstring;
enum Kind { Search, Todo, Audio, Timer, Control, Alert, Host };
inline constexpr const wchar_t* titles[] = {L"桌面搜索", L"待办", L"多媒体",    L"倒计时",
                                            L"桌屿",     L"提醒", L"DeskIsland"};
inline constexpr const wchar_t* types[] = {L"desktop-search", L"todo", L"audio", L"countdown"};
struct Tile {
    int x, y, w, h;
    bool enabled = true;
    Str monitor = L"primary";
};
inline constexpr int minTileHeight = 160; // DIP, shared by all tiles except the search bar.
inline constexpr int minSearchWidth = 240;
struct State {
    std::array<Tile, 4> tiles{{{32, 32, minSearchWidth, 48},
                               {32, 112, minSearchWidth, minTileHeight},
                               {288, 112, 240, minTileHeight},
                               {544, 112, minTileHeight, minTileHeight}}};
    std::vector<Task> tasks;
    std::vector<Preset> presets;
    int seconds = 0;
    bool imported = false;
};
Str uid();
int snap(int);
void resizeTile(Kind, Tile&, int, int);
void dragResize(Kind, Tile&, int dx, int dy);
bool upgradeDefaultLayout(State&);
State loadState(const fs::path&, bool legacy = false);
void saveState(const fs::path&, const State&, bool backup = false);
