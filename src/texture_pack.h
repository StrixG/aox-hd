// Replacement textures from xmlmod\textures.
#pragma once
#include <windows.h>

void installTexturePack();                            // does nothing without the folder (or that of texture_dump)
// full path of the texture being loaded, asked = the path in the texture object
const char* texturePath(const char* asked);
// <root>\<path without the extension>.<ext>, false = the path is not usable
bool textureFileName(char (&name)[MAX_PATH * 2], const char* root, const char* path, const char* ext);
