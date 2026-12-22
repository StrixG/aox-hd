// Resolution table and display mode switching.
#pragma once

extern "C" int __cdecl ResHeight(int w);     // height of the current / chosen mode of this width, 0 = unknown width
int resList(char* out, int cap);             // "1280x1024&#10;1920x1080..." for the Options combo; returns the length
extern bool (*gModeSupported)(int w, int h);  // set by msaa.cpp: can the adapter show this mode full screen
void installResolution();
