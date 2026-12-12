#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include <array>
struct Endpoint {
    std::wstring id, label;
};
struct Devices {
    std::vector<Endpoint> list;
    std::wstring selected;
};
using AudioState = std::array<Devices, 2>;
AudioState readAudio();
void watchAudio(HWND, UINT);
bool selectAudio(int, const std::wstring&);
template <class Apply>
bool setRoles(const std::array<std::wstring, 3>& old, const std::wstring& id, Apply apply) {
    for (int i = 0; i < 3; i++)
        if (!apply(i, id)) {
            while (i-- > 0)
                if (!old[i].empty())
                    apply(i, old[i]);
            return false;
        }
    return true;
}
