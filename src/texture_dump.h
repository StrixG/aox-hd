// Saving the game's textures to xmlmod\textures_dump.
#pragma once

void installTextureDump(const char* folder);
void textureDumpTick();                               // once per frame: goes through the archives, a little at a time
