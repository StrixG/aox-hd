// Full-screen window without a border (gfx_Borderless), and window <-> game coordinates.
#pragma once
#include <windows.h>

void installDisplay();
bool wantBorderless();                                // the option, once the game asks for full screen
void displayTick();                                   // once per frame: window position, cursor kept inside
void displayFocus(bool active);                       // from the window procedure
LPARAM mouseToGame(HWND h, LPARAM l);                 // client position in a mouse message -> logical mode
