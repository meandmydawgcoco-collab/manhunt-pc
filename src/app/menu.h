#pragma once
#include <cstdint>

// menu.cpp: the port's own menu over the game, F10 or Back and Start held together
void ToggleMenu();       // any thread
uint64_t MenuOpen();     // 0 closed, else a number that is new each time it opens
void DrawMenu(double fps);  // each frame inside the ImGui frame
