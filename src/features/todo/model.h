#pragma once
#include <string>
#include <vector>
#include <cstdint>
struct Task {
    std::wstring id, text, color = L"yellow";
    int64_t due = -1;
    std::wstring status;
};
inline constexpr const wchar_t* colors[] = {L"yellow", L"green", L"blue", L"orange", L"pink"};
int colorIndex(const std::wstring&);
bool valid(const Task&);
bool reorder(std::vector<Task>&, int from, int to);
int64_t wall();
std::vector<Task> checkTasks(std::vector<Task>&, int64_t now, bool allow);
int64_t nextTask(const std::vector<Task>&);
