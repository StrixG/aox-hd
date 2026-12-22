// Console variables added by the mod and the Options controls bound to them.
#pragma once

struct CvarHandle { int id; void* name; };            // game's cvar handle: id + refcounted name string
extern CvarHandle gInterp;                            // gfx_Interpolation (bool)
extern CvarHandle gAA;                                // gfx_AntiAliasing: 0 off, 1/2/3 = MSAA 2x/4x/8x
bool cvarsReady();                                    // registered by the game's start-up code
bool cvarBool(CvarHandle* h);
float cvarValue(CvarHandle* h);
void installCvars();
