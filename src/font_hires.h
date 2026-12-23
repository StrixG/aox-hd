// Sharp text under the interface scale: glyphs rasterized larger, in a second texture next to the game's one.
#pragma once
#include <d3d9.h>

void installHiresFonts();
// If the texture of stage 0 is a font: put the large one there. Returns what to give back to endHiresFont, 0 = no font.
IDirect3DBaseTexture9* beginHiresFont(IDirect3DDevice9* d);
void endHiresFont(IDirect3DDevice9* d, IDirect3DBaseTexture9* old);
