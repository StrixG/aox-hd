// gfx_Monitor: the monitor the game is shown on.
#pragma once
#include <windows.h>
#include <d3d9.h>

int monitorIndex(int wanted, int count);              // the monitor used for a value of the cvar: 0 if there is no such one
int monitorChosen();                                  // wanted now, the cvar or what was saved before it is known
UINT monitorForDevice(IDirect3D9* d);                 // the adapter to create the device on; remembered
UINT monitorPrimary();                                // the device is on the primary one after all, returns 0
bool monitorRect(HWND h, bool borderless, RECT* r);   // of the monitor the window belongs on
UINT monitorForModes(bool borderless);                // the adapter whose modes can be set
int monitorList(char* out, int cap);                  // {MONITORS} of the Options layout, returns the length
void monitorTick();
