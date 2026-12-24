// The port's own menu: mouse settings and a way out of the game, which an Xbox game has none of.
#include "menu.h"

#include "app/app.h"

#include <windows.h>

#include <imgui.h>

#include <algorithm>
#include <atomic>

#include "mouse.h"

namespace kernel { extern uint32_t g_console_language; }  // SDK patch 0010, settings file: language

namespace {

std::atomic<uint64_t> g_open{0};

void Percent(const char* label, uint32_t& value, int low, int high) {
    int v = int(value);
    if (ImGui::SliderInt(label, &v, low, high, "%d%%", ImGuiSliderFlags_AlwaysClamp)) value = uint32_t(v);
    if (ImGui::IsItemDeactivatedAfterEdit()) app::Save();
}

// the text on the disc, in the console's numbers
void Language() {
    static const uint32_t started = kernel::g_console_language;  // the game reads it once, as it starts
    static const struct { uint32_t id; const char* name; } kNames[] = {
        {1, "English"}, {3, "Deutsch"}, {4, "Fran\xC3\xA7" "ais"}, {5, "Espa\xC3\xB1ol"}, {6, "Italiano"}};
    const char* now = "English";
    for (auto& n : kNames) if (n.id == kernel::g_console_language) now = n.name;
    if (ImGui::BeginCombo("Language", now)) {
        for (auto& n : kNames)
            if (ImGui::Selectable(n.name, n.id == kernel::g_console_language)) kernel::g_console_language = n.id, app::Save();
        ImGui::EndCombo();
    }
    if (kernel::g_console_language != started) ImGui::TextDisabled("Changes the next time the game starts");
}

}  // namespace

void ToggleMenu() {
    static std::atomic<uint64_t> count{0};
    g_open = g_open ? 0 : ++count;
}

uint64_t MenuOpen() { return g_open; }

void DrawMenu(double) {
    static bool asked = false;  // Quit was chosen once
    static bool focus = false;
    static uint64_t shown = 0;
    if (!g_open) {
        shown = 0;
        return;
    }
    const ImGuiViewport* v = ImGui::GetMainViewport();
    ImGui::GetIO().FontGlobalScale = (std::max)(1.0f, v->Size.y / 720.0f) * 1.3f;
    ImGui::GetBackgroundDrawList()->AddRectFilled(v->Pos, ImVec2(v->Pos.x + v->Size.x, v->Pos.y + v->Size.y),
                                                  IM_COL32(0, 0, 0, 150));
    ImGui::SetNextWindowPos(v->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    bool fresh = shown != g_open;
    if (fresh) ImGui::SetNextWindowFocus(), shown = g_open, asked = false;
    ImGui::Begin("Manhunt PC", nullptr,
                 ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize |
                     ImGuiWindowFlags_NoSavedSettings);
    const float width = ImGui::GetFontSize() * 24;
    if (ImGui::Button("Back to the game", ImVec2(width, 0))) g_open = 0;
    if (!fresh && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) g_open = 0;
    if (fresh) ImGui::SetItemDefaultFocus(), ImGui::SetKeyboardFocusHere(-1);
    ImGui::SeparatorText("Mouse");
    ImGui::PushItemWidth(ImGui::GetFontSize() * 12);
    Percent("Speed", g_mouse_sensitivity, 10, 400);
    Percent("Up and down", g_mouse_vertical, 25, 200);
    ImGui::PopItemWidth();
    if (ImGui::Checkbox("Invert up and down", &g_mouse_invert)) app::Save();
    ImGui::SeparatorText("Text");
    ImGui::PushItemWidth(ImGui::GetFontSize() * 12);
    Language();
    ImGui::PopItemWidth();
    ImGui::Separator();
    if (!asked) {
        if (ImGui::Button("Quit to Windows", ImVec2(width, 0))) asked = focus = true;
    } else {
        ImGui::TextUnformatted("Anything since your last save is lost.");
        if (focus) ImGui::SetKeyboardFocusHere(), focus = false;  // the next button, for keys and controllers
        if (ImGui::Button("Quit now", ImVec2(width, 0))) PostMessageW(HWND(app::Window()), WM_CLOSE, 0, 0);
    }
    ImGui::TextDisabled("F10, or Back + Start held, closes this menu");
    ImGui::End();
}
