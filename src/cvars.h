// Console variables added by the mod and the Options controls bound to them.
#pragma once

struct CvarHandle { int id; void* name; };            // game's cvar handle: id + refcounted name string
extern CvarHandle gInterp;                            // gfx_Interpolation (bool)
extern CvarHandle gAA;                                // gfx_AntiAliasing: 0 off, 1/2/3 = MSAA 2x/4x/8x
extern CvarHandle gBorderless;                       // gfx_Borderless (bool): full-screen window instead of exclusive mode
extern CvarHandle gScale;                            // ui_Scale: step of the interface scale, see resolution.cpp
extern CvarHandle gMoveSway;                         // cam_MoveSway (bool): the camera tilts while it scrolls and zooms
extern CvarHandle gMonitor;                          // gfx_Monitor: number of the monitor, see monitor.cpp
extern CvarHandle gLanguage;                         // ui_Language: item of the list, see language.cpp
bool cvarsReady();                                    // registered by the game's start-up code
bool cvarBool(CvarHandle* h);
float cvarValue(CvarHandle* h);
void installCvars();
