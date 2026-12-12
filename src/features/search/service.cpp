#include "model.h"
#include <shlobj.h>
#include <shellapi.h>
#include <winrt/base.h>
#include <algorithm>
std::vector<Entry> filter(const std::vector<Entry>& all, const std::wstring& q) {
    std::vector<Entry> out;
    if (q.empty())
        return out;
    for (auto& e : all) {
        int pos = FindNLSStringEx(LOCALE_NAME_INVARIANT, FIND_FROMSTART | NORM_IGNORECASE, e.name.c_str(),
                                  -1, q.c_str(), -1, nullptr, nullptr, nullptr, 0);
        if (pos >= 0)
            out.push_back({e.name, e.path, pos});
    }
    return out;
}
int desktopIconSize() {
    DWORD px = 48, n = sizeof px;
    if (RegGetValue(HKEY_CURRENT_USER, LR"(Software\Microsoft\Windows\Shell\Bags\1\Desktop)", L"IconSize",
                    RRF_RT_REG_DWORD, nullptr, &px, &n) != ERROR_SUCCESS)
        return 48;
    return std::clamp(int(px), 16, 128);
}
static std::vector<Entry> scan() {
    std::vector<Entry> all;
    for (auto folder : {FOLDERID_Desktop, FOLDERID_PublicDesktop}) {
        PWSTR raw = nullptr;
        if (FAILED(SHGetKnownFolderPath(folder, 0, nullptr, &raw)))
            continue;
        std::wstring prefix = std::wstring(raw) + L"\\";
        CoTaskMemFree(raw);
        WIN32_FIND_DATA d{};
        HANDLE h = FindFirstFile((prefix + L"*").c_str(), &d);
        if (h == INVALID_HANDLE_VALUE)
            continue;
        do {
            if (d.dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM))
                continue;
            std::wstring n = d.cFileName;
            if (n == L"." || n == L"..")
                continue;
            if (n.size() > 4 && (!_wcsicmp(n.c_str() + n.size() - 4, L".lnk") ||
                                 !_wcsicmp(n.c_str() + n.size() - 4, L".url")))
                n.resize(n.size() - 4);
            all.push_back({n, prefix + d.cFileName});
        } while (FindNextFile(h, &d));
        FindClose(h);
    }
    return all;
}
void DesktopIndex::run() {
    winrt::init_apartment(winrt::apartment_type::single_threaded);
    std::unique_lock guard(lock);
    while (true) {
        ready.wait(guard, [&] { return stop || refresh || !queue.empty(); });
        if (stop)
            break;
        auto token = generation;
        bool scanned = refresh;
        if (refresh) {
            refresh = false;
            guard.unlock();
            auto a = scan();
            guard.lock();
            if (token != generation)
                continue;
            entries = std::move(a);
        } else {
            auto p = queue.back();
            queue.pop_back();
            active = p;
            int n = pixels;
            guard.unlock();
            HBITMAP raw = nullptr;
            {
                winrt::com_ptr<IShellItemImageFactory> f;
                if (SUCCEEDED(SHCreateItemFromParsingName(p.c_str(), nullptr, IID_PPV_ARGS(f.put()))))
                    f->GetImage({n, n}, SIIGBF_ICONONLY, &raw);
            }
            Bitmap b(raw, [](HBITMAP x) {
                if (x)
                    DeleteObject(x);
            });
            guard.lock();
            active.clear();
            if (token != generation)
                continue;
            if (cache.size() >= size_t(8000000 / (n * n * 4)))
                cache.erase(cache.begin());
            cache[p] = b;
        }
        PostMessage(target, msg, scanned, 0);
    }
    guard.unlock();
    winrt::uninit_apartment();
}
DesktopIndex::~DesktopIndex() {
    {
        std::lock_guard g(lock);
        stop = true;
    }
    ready.notify_one();
    if (worker.joinable())
        worker.join();
}
void DesktopIndex::close() {
    std::lock_guard g(lock);
    generation++;
    refresh = false;
    active.clear();
    queue.clear();
    entries.clear();
    cache.clear();
}
void DesktopIndex::open(HWND h, UINT m, int n) {
    close();
    std::lock_guard g(lock);
    target = h;
    msg = m;
    pixels = std::clamp(n, 32, 192);
    refresh = true;
    if (!worker.joinable())
        worker = std::thread([this] { run(); });
    ready.notify_one();
}
Bitmap DesktopIndex::icon(const std::wstring& p) {
    std::lock_guard g(lock);
    if (cache.contains(p))
        return cache.at(p);
    if (active != p && std::find(queue.begin(), queue.end(), p) == queue.end()) {
        if (queue.size() >= 48)
            queue.erase(queue.begin());
        queue.push_back(p);
        ready.notify_one();
    }
    return {};
}
std::vector<Entry> DesktopIndex::find(const std::wstring& q) {
    std::lock_guard g(lock);
    return filter(entries, q);
}
bool launchItem(HWND h, const std::wstring& p) {
    return INT_PTR(ShellExecute(h, L"open", p.c_str(), nullptr, nullptr, SW_SHOWNORMAL)) > 32;
}
