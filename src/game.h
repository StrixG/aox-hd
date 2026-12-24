// Engine globals used by more than one module. Addresses used in one place live next to their code.
#pragma once
#include "hook.h"

inline unsigned char* guiManager() { return *(unsigned char**)at(0xf9a494); }      // GUI desktop / manager
inline unsigned char* currentMatch() { return *(unsigned char**)at(0xac3ac4); }    // 0 in the menus
