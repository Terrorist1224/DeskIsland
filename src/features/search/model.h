#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include <mutex>
#include <condition_variable>
#include <thread>
#include <memory>
#include <map>
using Bitmap = std::shared_ptr<HBITMAP__>;
int desktopIconSize();
struct Entry {
    std::wstring name, path;
    int match = -1;
};
std::vector<Entry> filter(const std::vector<Entry>&, const std::wstring&);
class DesktopIndex {
    std::mutex lock;
    std::condition_variable ready;
    std::vector<Entry> entries;
    std::vector<std::wstring> queue;
    std::wstring active;
    std::map<std::wstring, Bitmap> cache;
    int pixels = 48;
    unsigned generation = 0;
    bool refresh = false, stop = false;
    HWND target{};
    UINT msg{};
    std::thread worker;
    void run();

  public:
    ~DesktopIndex();
    void open(HWND, UINT, int);
    void close();
    Bitmap icon(const std::wstring&);
    std::vector<Entry> find(const std::wstring&);
};
bool launchItem(HWND, const std::wstring&);
