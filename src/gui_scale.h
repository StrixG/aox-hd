// Interface scale on the D3D level: the game draws for the logical mode, the back buffer has the real size.
#pragma once
#include <d3d9.h>

void scaleHookDevice(IDirect3DDevice9* d);            // after CreateDevice
void scaleDeviceReady(UINT w, UINT h);                // after CreateDevice / Reset with this back buffer
