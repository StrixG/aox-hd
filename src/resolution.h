// Resolution table and display mode switching.
//
// With the interface scale (ui_Scale) the game works in a smaller "logical" mode: its GUI, mouse and layouts know only
// that one, while the back buffer has the real size (gui_scale.cpp translates between them on the D3D level).
#pragma once

struct Mode { int w, h;                      // real: ui_Resolution, back buffer
              int lw, lh; };                 // logical: what the game gets, equal to the real one at 100%
extern Mode gMode;                           // the mode set last (or being set); zeros before the first one
Mode logicalMode(int w, int h, int step);    // step = value of ui_Scale; limited so that at least 1280x1024 is left
int scaleList(char* out, int cap);           // "100%&#10;125%..." for the Options combo: the steps possible now

extern "C" int __cdecl ResHeight(int w);     // height of the current / chosen mode of this width, 0 = unknown width
int resList(char* out, int cap);             // "1280x1024&#10;1920x1080..." for the Options combo; returns the length
extern bool (*gModeSupported)(int w, int h);  // set by msaa.cpp: can the adapter show this mode full screen
void installResolution();
