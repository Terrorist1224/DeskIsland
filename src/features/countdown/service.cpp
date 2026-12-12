#include "model.h"
#include <algorithm>
#include <cstdlib>
static constexpr int unitSeconds[] = {3600, 60, 1};
int timeWheelValue(int seconds, int column, int offset) {
    const int range = column == 0 ? 25 : 60;
    const int value = seconds / unitSeconds[column] % range;
    return (value + offset % range + range) % range;
}
int adjust(int seconds, int column, int delta) {
    const int next = timeWheelValue(seconds, column, delta);
    // 24:00:00 is the only valid time at hour 24. Changing minutes or seconds leaves that hour.
    if (column == 0 && next == 24)
        return 86400;
    if (column != 0 && seconds == 86400 && next != 0)
        return next * unitSeconds[column];
    return seconds + (next - timeWheelValue(seconds, column, 0)) * unitSeconds[column];
}
void Countdown::start(int s, int64_t n, std::wstring title) {
    if (s < 1 || s > 86400)
        return;
    duration = s;
    left = s * 1000;
    deadline = n + left;
    phase = Running;
    color = rand() % 5;
    name = title;
}
int64_t Countdown::remaining(int64_t n) const {
    return phase == Running ? std::max<int64_t>(0, deadline - n) : left;
}
void Countdown::toggle(int64_t n) {
    if (phase == Running) {
        if (expire(n))
            return;
        left = remaining(n);
        phase = Paused;
    } else if (phase == Paused) {
        deadline = n + left;
        phase = Running;
    }
}
bool Countdown::expire(int64_t n) {
    if (phase != Running || n < deadline)
        return false;
    left = 0;
    phase = Ended;
    return true;
}
