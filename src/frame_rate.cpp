#include "frame_rate.h"
#include "camera_math.h"
#include "cvars.h"
#include "game_clock.h"
#include "hook.h"
#include <math.h>

static bool cvarOn(unsigned handle) { return cvarValue((CvarHandle*)handle) != 0; }
static void callVoid(unsigned fn, void* self) { ((void (__fastcall*)(void*, void*))fn)(self, 0); }

// ---- match camera ----
// 0x4b4de0, called by the match view on every render (0x443927), turned by 5 degrees and zoomed by 1 per frame while a
// key was held, and moved to the target position / angles / distance by a fixed fraction per frame.
struct Camera {
    void** vt;
    float x, y, z;                                    // +4
    float angle[2];                                   // +10 pitch, heading
    float dist;                                       // +18
    char pad1c[0x11c - 0x1c];
    int angleDirty, posDirty, pad124, dirty;          // +11c
    char pad12c[0x2d4 - 0x12c];
    float home[2]; int pad2dc;                        // +2d4 angles to return to (cam_RotateToCenter)
    float pendX, pendZ;                               // +2e0 not yet covered by the smoothing
    float pendAngle[2];                               // +2e8
    float pendDist;                                   // +2f0
    char pad2f4[0x2fc - 0x2f4];
    int flyFrom;                                      // +2fc scripted flight: game time of its last step, 0 = none
};
static_assert(sizeof(Camera) == 0x300, "camera layout");
enum { RotateXNeg = 0xac3a40, RotateXPos = 0xac3a38, RotateZPos = 0xac3a28, RotateZNeg = 0xac3a30, ZoomNeg = 0xac3a48, ZoomPos = 0xac3a50,
       CamIdleMove = 0xac4424, CamFreeRotation = 0xac4420, CamDynamic = 0xac4428, CamRotateToCenter = 0xac442c, CamLimitsEnable = 0xac4430 };
typedef int (__fastcall *PFNROTATE)(Camera*, void*, float dx, float dz);
typedef int (__fastcall *PFNZOOM)(Camera*, void*, float d);

static void cameraKeys(Camera* c, float n) {          // the calls keep the angles and the distance within their limits
    PFNROTATE rotate = (PFNROTATE)c->vt[0x18 / 4]; PFNZOOM zoom = (PFNZOOM)c->vt[0x40 / 4];
    if (cvarOn(RotateZPos)) rotate(c, 0, 0, 5 * n);
    if (cvarOn(RotateZNeg)) rotate(c, 0, 0, -5 * n);
    if (cvarOn(RotateXPos)) rotate(c, 0, 5 * n, 0);
    if (cvarOn(RotateXNeg)) rotate(c, 0, -5 * n, 0);
    if (cvarOn(ZoomNeg)) zoom(c, 0, -n);
    if (cvarOn(ZoomPos)) zoom(c, 0, n);
}
static void cameraAngles(Camera* c, double n) {       // 0x4b2b80 + 0x4b2d10
    bool home = cvarOn(CamRotateToCenter) && !cvarOn(CamFreeRotation) && cvarOn(CamLimitsEnable);
    float a0 = c->angle[0], a1 = c->angle[1];
    smoothAngles(c->angle, c->pendAngle, home ? c->home : 0, n);
    if (c->angle[0] != a0 || c->angle[1] != a1) c->angleDirty = c->dirty = 1;
}
static void cameraPosition(Camera* c, double n) {     // 0x4b2dc0
    double len = sqrt((double)c->pendX * c->pendX + (double)c->pendZ * c->pendZ);
    if (!(len > 0)) return;
    double part = smoothMove(len, 12, 0.6, n) / len;
    float dx = (float)(c->pendX * part), dz = (float)(c->pendZ * part);
    c->x += dx; c->z += dz; c->pendX -= dx; c->pendZ -= dz;
    c->posDirty = c->dirty = 1;
}
static void cameraDistance(Camera* c, double n) {     // 0x4b2f50: only moving away has a speed cap
    if (c->pendDist == 0) return;
    float d = (float)smoothMove(fabs(c->pendDist), c->pendDist > 0 ? 2 : 0, 0.4, n);
    if (c->pendDist < 0) d = -d;
    c->dist += d; c->pendDist -= d;
    c->posDirty = c->dirty = 1;
}
static void __fastcall HCameraUpdate(Camera* c, void*) {
    static FrameClock clock;
    double n = clock.advance();
    if (cvarOn(CamIdleMove)) callVoid(0x4b2b00, c);   // a function of the time
    cameraKeys(c, (float)n);
    bool smooth = cvarOn(CamDynamic);                 // off: the original functions jump to the target
    if (smooth) cameraAngles(c, n); else callVoid(0x4b2b80, c);
    // The flight goes by game ticks and divides the time passed by the time left. On a second frame of the tick that
    // finished it both are 0: NaN in the camera position. No time passed = nothing to do.
    if (c->flyFrom && c->flyFrom != *(int*)(*(char**)0xf9b5e8 + 0x4ec)) callVoid(0x4b4a30, c);
    if (smooth) { cameraPosition(c, n); cameraDistance(c, n); }
    else { callVoid(0x4b2dc0, c); callVoid(0x4b2f50, c); }
    ((void (__fastcall*)(Camera*, void*))c->vt[0xac / 4])(c, 0);
}
// ---- score screen ----
// The draw function 0x4a8d70 grew the bars and numbers (share shown +3d8, step +3dc) by one step per frame, the step
// itself getting smaller. The same sequence at 30 steps per second, linear in between; the last frame shows exactly 1.
static int __fastcall HScoreDraw(char* w, void*) {
    static FrameClock clock; static char* last; static double part;   // part of the current step already added
    float* share = (float*)(w + 0x3d8); float* step = (float*)(w + 0x3dc);
    double n = clock.advance();
    if (w != last || *share == 0) { last = w; part = 0; if (n > 1) n = 1; }   // opened or switched to another page
    if (*share < 1) {
        while (n > 0 && *share < 1) {
            double d = n < 1 - part ? n : 1 - part;
            *share += (float)(*step * d);
            part += d; n -= d;
            if (part >= 1) { part = 0; if (*step > 0.02f) *step -= 0.007f; }
        }
        if (*share > 1) *share = 1;
        callVoid(0x4a8790, w);
    }
    return ((int (__fastcall*)(void*, void*))0x6e1980)(w, 0);
}
void installFrameRateFixes() {
    static const unsigned char pCam[] = { 0xe8, 0xb4, 0x14, 0x07, 0x00 };                               // call 0x4b4de0
    patchCall(0x443927, pCam, sizeof pCam, (void*)HCameraUpdate);
    static const unsigned char pScore[] = { 0x56, 0x8b, 0xf1, 0xd9, 0x86, 0xd8, 0x03, 0x00, 0x00 };      // push esi; mov esi,ecx; fld [esi+3d8h]
    patchJump(0x4a8d70, pScore, sizeof pScore, (void*)HScoreDraw);
}
