#pragma once
#include "ui/components/canvas.h"
#include "features/audio/model.h"
#include "features/search/model.h"
#include <windowsx.h>
#include <commctrl.h>
#include <shellapi.h>
#include <algorithm>
#include <cmath>
#include <format>
#include <optional>
constexpr UINT trayMsg = WM_APP + 1, audioMsg = WM_APP + 2, searchMsg = WM_APP + 3;
struct Controller;
struct TextField;
struct Window : Canvas {
    Controller* app = nullptr;
    Kind kind = Host;
    HWND tooltip{}, hwnd{}, date{}, time{};
    HFONT pickerFont{};
    std::shared_ptr<TextField> input;
    int iconSize = 48;
    int columns() const {
        return std::max(1, int((w + .5f) / std::max(88, iconSize + 16)));
    }
    int scroll = 0, page = 0, choice = -1, drag = -1, hover = -1;
    bool sizing = false, moved = false, remind = false;
    POINT down{};
    RECT original{};
    int draft = 0, color = 0;
    struct WheelJump {
        double start = 0;
        float rows = 0;
        float offset(double now) const;
    };
    std::array<WheelJump, 3> jumps{};
    bool framePending = false;
    void animateTimer(bool active);
    void jumpWheel(int column, int delta);
    Str error, tipText;
    void updateTip();
    void create(Controller*, Kind);
    void destroy();
    void redraw();
    void draw();
    void layout();
    void clearInput();
    void clearPickers();
    void reset();
    void edit(Box, int limit, LPCWSTR cue);
    void pickers(Box);
    Str value() const;
    void setValue(const Str&);
    void focusInput();
    void drawInput();
    std::optional<LRESULT> inputMessage(UINT, WPARAM, LPARAM, float, float);
    void wheel(int, float, float);
    void dismiss();
    void control();
    void alert();
    void todo();
    void search();
    void audio();
    void countdown();
    void query();
    void saveTodo();
    void savePreset();
    void chooseDevice(int);
    void runTimer(int, Str = {});
    void finishLayout();
    void refreshResults();
    LRESULT handle(UINT, WPARAM, LPARAM);
};
struct Controller {
    fs::path file;
    State state;
    Window win[7];
    DesktopIndex index;
    std::vector<Entry> results;
    AudioState devices;
    Countdown clock;
    std::vector<Task> notices;
    bool development = false;
    bool snapshots = false, editing = false, preview = false, locked = false, probing = false,
         opening = false, animated = true;
    UINT taskbar = 0;
    int trayRetries = 0;
    int step = 0;
    bool commit(State next, bool backup = false);
    void init(bool);
    void quit();
    void showControl();
    void tray(bool);
    void sync();
    void editMode(bool);
    void tick(bool missed = false);
    void schedule();
    void showAlert(bool);
    void importFile();
    void readDevices();
    void probe();
    LRESULT host(UINT, WPARAM, LPARAM);
};
void registerWindows();
void attachDesktop(HWND);
void position(Window&);
void style(Window&);
void startup(bool);
bool autoRun();
Str executable();
