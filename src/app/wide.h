#pragma once
#include <cstdint>

// wide.cpp
extern bool g_ultrawide;  // settings file: ultrawide, fill screens wider than 16:9
extern uint32_t g_fov;    // settings file: fov, percent of the game's own view
float FrameShape();       // the shape the frame is shown at
struct View {
    float across, up;     // times what the game shows
};
View WorldViewScale();
bool KeepsShape();         // 2D pictures are drawn narrower to keep their shape
