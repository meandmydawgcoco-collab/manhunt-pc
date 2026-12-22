// Screens wider than 16:9, and the field of view. The world's camera takes its view window each frame at 0x18A6A9: the
// camera's own width and height (0x400480, 0x400484), plus what the game adds for a widescreen TV (0x4004E8, 0x4004EC:
// +0.04 and -0.06), over the zoom. The runtime shows the frame at frame_aspect's shape and keeps the 2D pictures in it
// as they are on a 16:9 screen (SDK patch 0007).
#include "xdk/hle.h"

#include "../app/wide.h"
#include "app/app.h"

namespace {
template <class T>
T& At(uint8_t* base, uint32_t va) {
    return *reinterpret_cast<T*>(base + va);
}
}  // namespace

void WorldView(X86Context&, uint8_t* base) {
    static float game[2], mine[2];
    float* add[2] = {&At<float>(base, 0x4004E8), &At<float>(base, 0x4004EC)};
    for (int i = 0; i < 2; i++)
        if (*add[i] != mine[i]) game[i] = *add[i];  // the game set its own since
    const View v = WorldViewScale();
    float w = At<float>(base, 0x400480), h = At<float>(base, 0x400484);
    *add[0] = mine[0] = v.across == 1 ? game[0] : (w + game[0]) * v.across - w;
    *add[1] = mine[1] = v.up == 1 ? game[1] : (h + game[1]) * v.up - h;
}

// 0x105CE2: [esp + 0x5C] is where the arrow goes across the screen, 0 to 1. 100 screens to the right tells the vertex
// shader to leave it over the world instead of drawing it nearer to the middle. The game drops sprites outside the
// screen while 0x3D824C is set, so that is off until the arrow is drawn (0x105F06)
static uint32_t g_clip;
void LockOnArrow(X86Context& ctx, uint8_t* base) {
    g_clip = At<uint32_t>(base, 0x3D824C);
    if (!KeepsShape()) return;
    At<uint32_t>(base, 0x3D824C) = 0;
    At<float>(base, ctx.esp + 0x5C) += 100;
}
void LockOnArrowDrawn(X86Context&, uint8_t* base) { At<uint32_t>(base, 0x3D824C) = g_clip; }

// 0x17D286 to 0x17D3EA: "REC", the red dot and the time on the camcorder view. They are drawn into a 512x512 picture that is
// then stretched over the whole frame, so the runtime leaves them alone: made narrower around the middle here. The first
// arguments are x, y, width, height, from 0 to 1; a text has the string before them and its scale as the size
static void Narrow(uint8_t* base, uint32_t x, uint32_t width) {
    if (!KeepsShape()) return;
    const float by = app::ScreenSpaceNarrowing();
    At<float>(base, x) = (At<float>(base, x) - 0.5f) * by + 0.5f;
    At<float>(base, width) *= by;
}
void CamcorderBox(X86Context& ctx, uint8_t* base) { Narrow(base, ctx.esp, ctx.esp + 8); }
void CamcorderText(X86Context& ctx, uint8_t* base) { Narrow(base, ctx.esp + 4, ctx.esp + 12); }

// 0x145BB5: [esp + 0x14] is how far across one of the glow's copies of that picture goes, read from a table just before. In
// screens, so a wide frame would smear the text sideways until the numbers run together
void CamcorderGlow(X86Context& ctx, uint8_t* base) {
    if (KeepsShape()) At<float>(base, ctx.esp + 0x14) *= app::ScreenSpaceNarrowing();
}
