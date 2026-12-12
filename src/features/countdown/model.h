#pragma once
#include <string>
#include <cstdint>
struct Preset {
    std::wstring id, name;
    int seconds;
};
int timeWheelValue(int seconds, int column, int offset);
int adjust(int seconds, int column, int delta);
struct Countdown {
    enum Phase { Ready, Running, Paused, Ended } phase = Ready;
    int duration = 0, color = 0;
    int64_t deadline = 0, left = 0;
    std::wstring name;
    void start(int seconds, int64_t now, std::wstring title = {});
    int64_t remaining(int64_t now) const;
    void toggle(int64_t now);
    bool expire(int64_t now);
};
