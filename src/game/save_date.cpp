// The save list draws each save's date as "%02d %s %04d %02d:%02d:%02d" (0x15C4F0), the month's name looked up by
// its number at +0x4D of the entry (0x54 bytes, edi). An entry whose date is not filled in yet has any month there,
// and a month outside 1 to 12 finds no name: the game then reads the length of a null string and crashes. Such a date
// takes the game's own path for a save without one, "-- --- ---- --:--:--".
#include "xdk/hle.h"

bool SaveDateUnset(X86Context& ctx, uint8_t* base) {
    uint8_t day = base[ctx.edi + 0x4C], month = base[ctx.edi + 0x4D];
    return month < 1 || month > 12 || day < 1 || day > 31;
}
