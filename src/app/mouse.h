#pragma once
#include <cstdint>

// keyboard.cpp: the mouse as the PC version has it
extern bool g_mouse_invert;           // settings file: mouse_invert
extern uint32_t g_mouse_sensitivity;  // settings file: mouse_sensitivity, percent
extern uint32_t g_mouse_vertical;     // settings file: mouse_vertical, percent of it

struct MouseTurn {
    float right, down;  // degrees
};
MouseTurn MouseLook();  // the player's update, once a frame while under control: how far the mouse went since the last
void MouseWindow(void* hwnd);
bool MouseMessage(void* hwnd, uint32_t msg, uintptr_t wp, intptr_t lp, intptr_t* result);
