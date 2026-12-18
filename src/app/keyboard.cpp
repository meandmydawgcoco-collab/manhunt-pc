// Keyboard and mouse as the first controller, while the game window has focus. A plugged in controller still works:
// both are read and the keys are added on top of it.
//
//   W A S D        left stick (move)            arrow keys     right stick (look)
//   Space          A                            E              B
//   R              X                            F              Y
//   Left mouse     right trigger                Right mouse    left trigger
//   Shift          left stick click             Ctrl           right stick click
//   Z              black                        C              white
//   Enter          Start                        Tab or Esc     Back
//   1 2 3 4        d-pad up, down, left, right
//
// MANHUNT_INPUT, for tests: "seconds:KEYS,seconds:KEYS", KEYS the names below joined by +, each held 0.2 s.
#include <windows.h>

#include <chrono>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "core/input.h"

namespace {

enum Bit : uint32_t {
    kUp = 1, kDown = 2, kLeft = 4, kRight = 8, kStart = 16, kBack = 32, kLThumb = 64, kRThumb = 128,
    kA = 1 << 8, kB = 1 << 9, kX = 1 << 10, kY = 1 << 11, kBlack = 1 << 12, kWhite = 1 << 13, kLT = 1 << 14,
    kRT = 1 << 15, kMoveUp = 1 << 16, kMoveDown = 1 << 17, kMoveLeft = 1 << 18, kMoveRight = 1 << 19,
    kLookUp = 1 << 20, kLookDown = 1 << 21, kLookLeft = 1 << 22, kLookRight = 1 << 23,
};

struct Key {
    int vk;
    uint32_t bit;
    const char* name;
};

constexpr Key kKeys[] = {
    {'W', kMoveUp, "W"},          {'S', kMoveDown, "S"},       {'A', kMoveLeft, "A"},
    {'D', kMoveRight, "D"},       {VK_UP, kLookUp, "UP"},      {VK_DOWN, kLookDown, "DOWN"},
    {VK_LEFT, kLookLeft, "LEFT"}, {VK_RIGHT, kLookRight, "RIGHT"},
    {VK_SPACE, kA, "SPACE"},      {'E', kB, "E"},              {'R', kX, "R"},
    {'F', kY, "F"},               {VK_LBUTTON, kRT, "LMB"},    {VK_RBUTTON, kLT, "RMB"},
    {VK_SHIFT, kLThumb, "SHIFT"}, {VK_CONTROL, kRThumb, "CTRL"},
    {'Z', kBlack, "Z"},           {'C', kWhite, "C"},          {VK_RETURN, kStart, "ENTER"},
    {VK_TAB, kBack, "TAB"},       {VK_ESCAPE, kBack, "ESC"},   {'1', kUp, "1"},
    {'2', kDown, "2"},            {'3', kLeft, "3"},           {'4', kRight, "4"},
};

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
                    if (names.compare(a, b - a, k.name) == 0) st.bits |= k.bit;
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

int16_t Axis(bool negative, bool positive, int16_t current) {
    if (negative == positive) return current;
    return positive ? 32767 : -32768;
}

}  // namespace

void KeyboardPad(int port, input::Pad& p) {
    if (port != 0) return;
    uint32_t held = Scripted();
    if (Focused())
        for (const Key& k : kKeys)
            if (GetAsyncKeyState(k.vk) & 0x8000) held |= k.bit;
    // the first controller is always there, so the game never asks for one with the keyboard in hand
    p.connected = true;
    if (!held) return;
    p.buttons |= uint16_t(held & 0xFF);
    for (int i = 0; i < 8; i++)
        if (held & (1u << (8 + i))) p.analog[i] = 0xFF;
    p.lx = Axis(held & kMoveLeft, held & kMoveRight, p.lx);
    p.ly = Axis(held & kMoveDown, held & kMoveUp, p.ly);
    p.rx = Axis(held & kLookLeft, held & kLookRight, p.rx);
    p.ry = Axis(held & kLookDown, held & kLookUp, p.ry);
}
