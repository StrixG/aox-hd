// Engine globals used by more than one module. Addresses are for Exigo.exe RU 1.4,
// SHA-1 e79a7190b2a65b476b7680c211164cc151f38129. Addresses used in one place live next to their code.
#pragma once

inline unsigned char* guiManager() { return *(unsigned char**)0xf9a494; }      // GUI desktop / manager
inline unsigned char* currentMatch() { return *(unsigned char**)0xac3ac4; }    // 0 in the menus
