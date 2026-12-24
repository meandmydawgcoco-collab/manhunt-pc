#include "app/app.h"
#include "core/input.h"

#include "../app/menu.h"
#include "../app/mouse.h"
#include "../app/wide.h"

namespace kernel { extern uint32_t g_console_language; }  // SDK patch 0010, settings file: language

void KeyboardPad(int port, input::Pad& pad);  // src/app/keyboard.cpp

// what the runtime asks of the game; strings must be set, hooks may stay null
const app::GameInfo app::kGame = {
    .title = L"Manhunt PC",                // window and splash
    .short_title = L"Manhunt",              // message boxes
    .name = L"Manhunt",                     // window classes, crash dumps, handover event
    .log = "manhunt",                       // log file prefix
    .settings = "settings.toml",          // settings file beside the exe
    .splash = L"splash",                  // optional splash.png or splash.bmp beside the exe
    .missing = L"Put the game in the assets folder: its disc image (.iso), or default.xbe with its folders beside it.",
    .images = {{"default.xbe", "Manhunt"}},  // each recompiled xbe and its exe, for title launches
    .options = {{"mouse_sensitivity", nullptr, &g_mouse_sensitivity}, {"mouse_vertical", nullptr, &g_mouse_vertical},
                {"mouse_invert", &g_mouse_invert, nullptr},
                {"ultrawide", &g_ultrawide, nullptr}, {"fov", nullptr, &g_fov},
                {"language", nullptr, &kernel::g_console_language}},
    .load = nullptr,                      // reads more from the settings file's toml::table
    .save = nullptr,                      // writes more into it
    .init = nullptr,                      // after the settings load, before the window and boot
    .loaded = nullptr,                    // image in memory, before its entry point runs
    .window = MouseWindow,                // the game window is up
    .message = MouseMessage,              // window messages first; true takes one
    .ui = DrawMenu,                       // F10: the port's own menu
    .pad = KeyboardPad,                        // changes a polled pad
    .rumble = nullptr,                    // changes a rumble before it is set
    .frame_aspect = FrameShape,           // screens wider than 16:9
};
