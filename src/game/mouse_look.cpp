// The player reads the look stick at 0x17100F (esi the player, +0x4A0 the stick across, +0x4A4 up), only while under control.
// The mouse turns him here, before the game moves him: his heading (+0x340, degrees, less is right) and the camera's height
// (+0x864, -50 to 60, more looks down; the game keeps it in range).
#include "xdk/hle.h"

#include "../app/mouse.h"

namespace {
template <class T>
T& At(uint8_t* base, uint32_t va) {
    return *reinterpret_cast<T*>(base + va);
}
}  // namespace

void PlayerLook(X86Context& ctx, uint8_t* base) {
    const uint32_t me = ctx.esi;
    MouseTurn m = MouseLook();
    if (m.right == 0 && m.down == 0) return;
    // the first person view moves by the stick, 2.15 degrees a frame at its end
    if (At<uint32_t>(base, me + 0x844) & 0x40000) {
        At<float>(base, me + 0x4A0) += m.right / 2.15f;
        At<float>(base, me + 0x4A4) -= m.down / 2.15f;
        return;
    }
    // what stops the game's own turn (0xFF060): an execution, a fall, a script
    if (At<uint32_t>(base, me + 0x3F8) || At<uint32_t>(base, me + 0x3F4) || At<float>(base, me + 0x3FC) > 0 ||
        (At<uint32_t>(base, me + 0x338) & 0x800))
        return;
    float h = At<float>(base, me + 0x340) - m.right;
    while (h < 0) h += 360;
    while (h >= 360) h -= 360;
    At<float>(base, me + 0x340) = h;
    float v = At<float>(base, me + 0x864) + m.down;
    At<float>(base, me + 0x864) = v < -50 ? -50 : v > 60 ? 60 : v;
}
