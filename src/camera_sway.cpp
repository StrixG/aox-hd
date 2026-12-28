#include "camera_sway.h"
#include "cvars.h"
#include "hook.h"

// Scrolling 0x4b4390(dx, dz) also turns the camera by -0.3 of the step (pitch by dz, heading by dx), zooming 0x4b31a0(d) adds
// d to the pitch; the smoothing then brings the camera back to its home angles, so every movement looks like a swing.
// Both only add to the pending turn (+2e8 pitch, +2ec heading): with the option off its old value is put back.
// The game's own cam_IdleMove (0x4b2b00) is another thing: a constant slow sway that does not depend on movement.
typedef int (__fastcall *PFNSCROLL)(char* cam, void*, float dx, float dz);
typedef int (__fastcall *PFNZOOM)(char* cam, void*, float d);
static PFNSCROLL oScroll;
static PFNZOOM oZoom;
struct Turn { float pitch, heading; };
static Turn& pendingTurn(char* cam) { return *(Turn*)(cam + 0x2e8); }
static bool swayOff() { return cvarsReady() && !cvarBool(&gMoveSway); }

static int __fastcall HScroll(char* cam, void*, float dx, float dz) {
    Turn before = pendingTurn(cam);
    int r = oScroll(cam, 0, dx, dz);
    if (swayOff()) pendingTurn(cam) = before;
    return r;
}
static int __fastcall HZoom(char* cam, void*, float d) {
    Turn before = pendingTurn(cam);
    int r = oZoom(cam, 0, d);
    if (swayOff()) pendingTurn(cam) = before;
    return r;
}
void installCameraSway() {
    static const unsigned char pScroll[] = { 0x83, 0xec, 0x20, 0x56, 0x8b, 0xf1 };                          // sub esp,20h; push esi; mov esi,ecx
    static const unsigned char pZoom[] = { 0x56, 0x8b, 0xf1, 0x8b, 0x86, 0x2c, 0x01, 0x00, 0x00 };          // push esi; mov esi,ecx; mov eax,[esi+12ch]
    oScroll = (PFNSCROLL)hookFn(at(0x4b4390), pScroll, sizeof pScroll, (void*)HScroll);
    oZoom = (PFNZOOM)hookFn(at(0x4b31a0), pZoom, sizeof pZoom, (void*)HZoom);
}
