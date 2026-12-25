#include "wide.h"

#include <algorithm>

#include "app/app.h"

bool g_ultrawide = true;
uint32_t g_fov = 100;

namespace {
constexpr float kWide = 16.0f / 9.0f;
}

float FrameShape() {
    if (!app::Widescreen()) return 4.0f / 3.0f;
    if (!g_ultrawide) return kWide;
    app::Mode m = app::CachedOutput();
    float shape = m.height ? float(m.width) / m.height : kWide;
    return shape > kWide * 1.01f ? std::min(shape, 5.4f) : kWide;  // up to three 16:9 screens side by side
}

View WorldViewScale() {
    float fov = std::clamp(g_fov, 60u, 160u) / 100.0f;
    float shape = FrameShape();
    // the game's own widescreen view, 0.74 by 0.487, is 1.52 across: on a 16:9 screen everything came out 17% too wide
    return {shape >= kWide ? shape / (0.74f / 0.486875f) * fov : fov, fov};
}

bool KeepsShape() { return app::ScreenSpaceNarrowing() > 0; }
