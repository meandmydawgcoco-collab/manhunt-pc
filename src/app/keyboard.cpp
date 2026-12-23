// Keyboard and mouse as the first controller, laid out like the PC version. A plugged in controller still works: both are
// read and the keys are added on top of it.
//
// Playing:
//   mouse          turn, look up and down       W A S D        walk, step left and right
//   Left mouse     A (attack, execute, shoot)   Right mouse    left trigger (lock on, aim)
//   Middle mouse   X (hard attack, reload)      R              the same
//   E              Y (use, wall)                Q              B (swap item)
//   Shift          right trigger (sprint)       Ctrl           walk softly
//   V              right stick click (free aim) C              left stick click
//   Space          A                            Z, X           white, black
//   1 2 3 4        d-pad up, down, left, right  arrow keys     right stick (look)
//   Enter, Esc     Start (pause)                Tab            Back
// F10, or Back and Start held together: the port's own menu (src/app/menu.cpp), with Quit.
// Menus: arrow keys, W A S D or 1 2 3 4 choose; Enter, Space or left mouse is A, Esc, Q or right mouse is B.
//
// The mouse turns the player inside the game's own update (src/game/mouse_look.cpp calls MouseLook), and while keyboard and
// mouse are used the game plays with its own "Dual thumbstick movement", where the left stick steps sideways.
//
// MANHUNT_INPUT, for tests: "seconds:KEYS,seconds:KEYS", KEYS the names below joined by +, each held 0.2 s.
#include "app/app.h"
#include "kernel/kernel.h"  // before windows.h, which defines small

#include <windows.h>

#include <imgui.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "core/input.h"
#include "menu.h"
#include "mouse.h"

bool g_mouse_invert = false;
uint32_t g_mouse_sensitivity = 100;  // percent
uint32_t g_mouse_vertical = 100;     // percent of it, for up and down

namespace {

enum Bit : uint32_t {
    kUp = 1, kDown = 2, kLeft = 4, kRight = 8, kStart = 16, kBack = 32, kLThumb = 64, kRThumb = 128,
    kA = 1 << 8, kB = 1 << 9, kX = 1 << 10, kY = 1 << 11, kBlack = 1 << 12, kWhite = 1 << 13, kLT = 1 << 14,
    kRT = 1 << 15, kMoveUp = 1 << 16, kMoveDown = 1 << 17, kMoveLeft = 1 << 18, kMoveRight = 1 << 19,
    kLookUp = 1 << 20, kLookDown = 1 << 21, kLookLeft = 1 << 22, kLookRight = 1 << 23, kSoft = 1 << 24,
};

struct Key {
    int vk;
    uint32_t play;  // while the player is under control
    uint32_t menu;  // everywhere else
    const char* name;
};

constexpr Key kKeys[] = {
    {'W', kMoveUp, kUp, "W"},
    {'S', kMoveDown, kDown, "S"},
    {'A', kMoveLeft, kLeft, "A"},
    {'D', kMoveRight, kRight, "D"},
    {VK_UP, kLookUp, kUp, "UP"},
    {VK_DOWN, kLookDown, kDown, "DOWN"},
    {VK_LEFT, kLookLeft, kLeft, "LEFT"},
    {VK_RIGHT, kLookRight, kRight, "RIGHT"},
    {'1', kUp, kUp, "1"},
    {'2', kDown, kDown, "2"},
    {'3', kLeft, kLeft, "3"},
    {'4', kRight, kRight, "4"},
    {VK_LBUTTON, kA, kA, "LMB"},
    {VK_RBUTTON, kLT, kB, "RMB"},
    {VK_MBUTTON, kX, 0, "MMB"},
    {VK_SPACE, kA, kA, "SPACE"},
    {'R', kX, kX, "R"},
    {'E', kY, kY, "E"},
    {'Q', kB, kB, "Q"},
    {VK_SHIFT, kRT, 0, "SHIFT"},
    {VK_CONTROL, kSoft, 0, "CTRL"},
    {'V', kRThumb, 0, "V"},
    {'C', kLThumb, 0, "C"},
    {'Z', kWhite, kWhite, "Z"},
    {'X', kBlack, kBlack, "X"},
    {VK_RETURN, kStart, kStart | kA, "ENTER"},
    {VK_ESCAPE, kStart, kB, "ESC"},
    {VK_TAB, kBack, kBack, "TAB"},
};

// ---- the mouse

constexpr uint32_t kDualStick = 0x2ECA7C;  // the game's Controls setting: 0 single thumbstick movement, 1 dual
constexpr double kDegreesPerCount = 0.06;  // at 100 percent

std::atomic<int> g_dx{0}, g_dy{0};           // counts not used yet
std::atomic<uint64_t> g_played{0};           // when the game last updated the player under control
std::atomic<bool> g_captured{false};         // the pointer belongs to the game
std::atomic<bool> g_hidden{false};           // the pointer is not shown over the window
std::atomic<uint64_t> g_moved{0};            // when the mouse last moved
constexpr uint64_t kPointerRest = 2000;      // ms after which a resting pointer hides in menus and videos
std::atomic<bool> g_keys{false};             // keyboard and mouse were used last, not a controller
bool g_forced = false;                       // kDualStick is ours, g_choice the player's own
uint32_t g_choice = 0;

bool Playing() { return GetTickCount64() - g_played.load() < 250; }

// while the player is under control the pointer stays in the window and hidden; in menus and videos, which it does nothing
// for, it hides when it rests; over the port's own menu it always shows
void Capture(bool on, bool hide) {
    HWND hwnd = HWND(app::Window());
    if (on) {
        RECT r;
        GetClientRect(hwnd, &r);
        MapWindowPoints(hwnd, nullptr, reinterpret_cast<POINT*>(&r), 2);
        ClipCursor(&r);
    }
    if (g_captured.exchange(on) != on) {
        g_dx = 0, g_dy = 0;
        if (!on) ClipCursor(nullptr);
    }
    if (g_hidden.exchange(hide) != hide) PostMessageW(hwnd, WM_SETCURSOR, WPARAM(hwnd), MAKELPARAM(HTCLIENT, WM_MOUSEMOVE));
}

bool Focused() {
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    return pid == GetCurrentProcessId();
}

struct Step {
    double at;
    uint32_t bits;
};

std::vector<Step> Script() {
    std::vector<Step> steps;
    const char* s = std::getenv("MANHUNT_INPUT");
    if (!s) return steps;
    std::string all = s;
    size_t start = 0;
    while (start < all.size()) {
        size_t end = all.find(',', start);
        if (end == std::string::npos) end = all.size();
        std::string part = all.substr(start, end - start);
        size_t colon = part.find(':');
        if (colon != std::string::npos) {
            Step st{std::atof(part.substr(0, colon).c_str()), 0};
            std::string names = part.substr(colon + 1) + "+";
            size_t a = 0;
            for (size_t b = names.find('+'); b != std::string::npos; a = b + 1, b = names.find('+', a))
                for (const Key& k : kKeys)
                    if (names.compare(a, b - a, k.name) == 0) st.bits |= 1u << (&k - kKeys);
            steps.push_back(st);
        }
        start = end + 1;
    }
    return steps;
}

uint32_t Scripted() {
    static const std::vector<Step> steps = Script();
    static const auto t0 = std::chrono::steady_clock::now();
    if (steps.empty()) return 0;
    double now = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    uint32_t bits = 0;
    for (const Step& st : steps)
        if (now >= st.at && now < st.at + 0.2) bits |= st.bits;
    return bits;
}

int16_t Axis(bool negative, bool positive, int16_t current, int16_t full) {
    if (negative == positive) return current;
    return positive ? full : int16_t(-full);
}

// MANHUNT_LIVE, for tests: a file read at every poll, "KEYS lx ly rx ry mousex mousey", so a script can play in a window
// that is not in front. Not set, nothing is read.
struct Live { uint32_t bits = 0; int lx = 0, ly = 0, rx = 0, ry = 0, dx = 0, dy = 0; };
Live ReadLive() {
    Live l;
    static const char* path = std::getenv("MANHUNT_LIVE");
    if (!path) return l;
    if (FILE* f = std::fopen(path, "rb")) {
        char names[256] = "";
        if (std::fscanf(f, "%255s %d %d %d %d %d %d", names, &l.lx, &l.ly, &l.rx, &l.ry, &l.dx, &l.dy) >= 1) {
            std::string n = std::string(names) + "+";
            size_t a = 0;
            for (size_t b = n.find('+'); b != std::string::npos; a = b + 1, b = n.find('+', a))
                for (const Key& k : kKeys)
                    if (n.compare(a, b - a, k.name) == 0) l.bits |= 1u << (&k - kKeys);
        }
        std::fclose(f);
    }
    return l;
}

}  // namespace

void MouseWindow(void* hwnd) {
    RAWINPUTDEVICE mouse{1, 2, 0, HWND(hwnd)};
    RegisterRawInputDevices(&mouse, 1, sizeof(mouse));
    // ImGui answers WM_SETCURSOR before MouseMessage gets it, with its arrow, so the pointer never hid
    std::lock_guard lock(app::UiLock());
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
}

bool MouseMessage(void*, uint32_t msg, uintptr_t wp, intptr_t lp, intptr_t* result) {
    // F10 alone is a system key: Windows would wait for a menu bar's letter after it
    if ((msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN) && wp == VK_F10) {
        if (!(lp & (1 << 30))) ToggleMenu();  // not again while held
        *result = 0;
        return true;
    }
    if (msg == WM_SETCURSOR && LOWORD(lp) == HTCLIENT) {
        SetCursor(g_hidden ? nullptr : LoadCursorW(nullptr, MAKEINTRESOURCEW(32512)));  // the arrow
        *result = TRUE;
        return true;
    }
    if (msg == WM_INPUT) {
        RAWINPUT in;
        UINT size = sizeof(in);
        if (GetRawInputData(HRAWINPUT(lp), RID_INPUT, &in, &size, sizeof(RAWINPUTHEADER)) != UINT(-1) &&
            in.header.dwType == RIM_TYPEMOUSE && !(in.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE)) {
            if (in.data.mouse.lLastX || in.data.mouse.lLastY) g_moved = GetTickCount64();
            if (g_captured) {
                g_dx += in.data.mouse.lLastX;
                g_dy += in.data.mouse.lLastY;
                if (in.data.mouse.lLastX || in.data.mouse.lLastY) g_keys = true;
            }
        }
    }
    return false;  // the default handling cleans up
}

MouseTurn MouseLook() {
    g_played = GetTickCount64();
    if (g_keys && !g_forced) {
        g_choice = kernel::R32(kDualStick);
        kernel::W32(kDualStick, 1);
        g_forced = true;
    }
    double k = kDegreesPerCount * g_mouse_sensitivity / 100.0;
    int dx = g_dx.exchange(0), dy = g_dy.exchange(0);
    return {float(dx * k), float((g_mouse_invert ? -dy : dy) * k * g_mouse_vertical / 100.0)};
}

void KeyboardPad(int port, input::Pad& p) {
    if (port != 0) return;
    bool play = Playing(), focused = Focused();
    // Back and Start held together for half a second, on a controller, open and close the port's menu
    static uint64_t both = 0;
    constexpr uint16_t kBoth = kStart | kBack;
    if ((p.buttons & kBoth) != kBoth) both = 0;
    else if (!both) both = GetTickCount64();
    else if (both != ~0ull && GetTickCount64() - both > 500) both = ~0ull, ToggleMenu();
    // a controller in use takes over from the keys: its player's own Controls setting comes back, as it does in menus,
    // where the game shows and saves it
    bool pad_used = p.buttons || std::any_of(std::begin(p.analog), std::end(p.analog), [](uint8_t v) { return v > 40; }) ||
                    std::abs(int(p.lx)) > 12000 || std::abs(int(p.ly)) > 12000 || std::abs(int(p.rx)) > 12000 ||
                    std::abs(int(p.ry)) > 12000;
    if (pad_used) g_keys = false;
    const bool pad_held = p.buttons || std::any_of(std::begin(p.analog), std::end(p.analog), [](uint8_t v) { return v > 40; });
    // the first controller is always there, so the game never asks for one with the keyboard in hand
    p.connected = true;

    uint32_t down = Scripted();  // by the key's place in kKeys
    Live live = ReadLive();
    down |= live.bits;
    if (live.lx | live.ly | live.rx | live.ry) p.lx = int16_t(live.lx), p.ly = int16_t(live.ly), p.rx = int16_t(live.rx), p.ry = int16_t(live.ry);
    if (live.dx | live.dy) g_dx += live.dx, g_dy += live.dy, g_keys = true;
    bool overlay = MenuOpen();
    if (focused && !overlay)
        for (const Key& k : kKeys)
            if (GetAsyncKeyState(k.vk) & 0x8000) down |= 1u << (&k - kKeys);
    Capture(focused && play && !overlay, focused && !overlay && (play || GetTickCount64() - g_moved > kPointerRest));

    // a key held as a menu closes or opens keeps doing nothing until it is let go: the Enter that chose "Continue" would
    // pause again
    static bool was_play = false;
    static uint32_t stale = 0;
    static bool was_overlay = false;
    if (play != was_play || overlay != was_overlay) stale = down, was_play = play, was_overlay = overlay;
    stale &= down;
    down &= ~stale;

    static bool pad_stale = false;
    // the port's menu has the controller and the keys; opened in the middle of the game, it pauses it first
    static uint64_t pause_until = 0;
    if (overlay) {
        static uint64_t opened = 0;
        if (opened != MenuOpen()) opened = MenuOpen(), pause_until = play ? GetTickCount64() + 150 : 0;
        input::Pad none{};
        none.connected = true;
        if (GetTickCount64() < pause_until) none.buttons = kStart;
        p = none;
        pad_stale = true;
        return;
    }
    // the button that closed it is not the game's either
    if (pad_stale) {
        pad_stale = pad_held;
        p.buttons = 0;
        std::fill(std::begin(p.analog), std::end(p.analog), uint8_t(0));
    }

    uint32_t held = 0;
    for (const Key& k : kKeys)
        if (down & (1u << (&k - kKeys))) held |= play ? k.play : k.menu;
    if (held) g_keys = true;
    if (g_forced && (!g_keys || !play)) {
        kernel::W32(kDualStick, g_choice);
        g_forced = false;
    }
    if (!held) return;
    p.buttons |= uint16_t(held & 0xFF);
    for (int i = 0; i < 8; i++)
        if (held & (1u << (8 + i))) p.analog[i] = 0xFF;
    // the further the stick, the faster: softly is about a third of the way
    const int16_t full = held & kSoft ? 13000 : 32767;
    p.lx = Axis(held & kMoveLeft, held & kMoveRight, p.lx, full);
    p.ly = Axis(held & kMoveDown, held & kMoveUp, p.ly, full);
    p.rx = Axis(held & kLookLeft, held & kLookRight, p.rx, 32767);
    p.ry = Axis(held & kLookDown, held & kLookUp, p.ry, 32767);
}
