#include "model.h"
#include <chrono>
#include <algorithm>
int colorIndex(const std::wstring& s) {
    return int(std::find(std::begin(colors), std::end(colors), s) - colors);
}
int64_t wall() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}
bool valid(const Task& t) {
    return !t.id.empty() && t.id.size() <= 64 && t.text.size() <= 2000 &&
           t.text.find_first_not_of(L" \t\n\r") != t.text.npos && colorIndex(t.color) < 5 &&
           (t.due == -1 ? t.status.empty()
                        : t.due >= 0 && t.due <= 253402300799000LL &&
                              (t.status == L"pending" || t.status == L"notified" || t.status == L"missed"));
}
bool reorder(std::vector<Task>& a, int f, int t) {
    if (f == t || f < 0 || t < 0 || size_t(std::max(f, t)) >= a.size())
        return false;
    auto v = a[f];
    a.erase(a.begin() + f);
    a.insert(a.begin() + t, v);
    return true;
}
std::vector<Task> checkTasks(std::vector<Task>& a, int64_t now, bool allow) {
    std::vector<Task> out;
    for (auto& t : a)
        if (t.status == L"pending" && t.due <= now) {
            t.status = allow && now - t.due < 3000 ? L"notified" : L"missed";
            if (t.status == L"notified")
                out.push_back(t);
        }
    return out;
}
int64_t nextTask(const std::vector<Task>& a) {
    int64_t n = INT64_MAX;
    for (auto& t : a)
        if (t.status == L"pending")
            n = std::min(n, t.due);
    return n;
}
