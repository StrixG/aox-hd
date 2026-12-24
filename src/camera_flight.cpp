#include "camera_flight.h"
#include "camera_math.h"
#include "hook.h"
#include "interp_track.h"
#include <string.h>

// The flights read the game time (+0x4ec, whole milliseconds, one step per tick). Between ticks the time is continued by the
// phase of the tick, at most to the next one, so it never runs backwards and stops together with a paused game.
static double flightTime() {
    static double last; static int lastTick;
    int now = *(int*)(*(char**)at(0xf9b5e8) + 0x4ec);
    ITime t;
    double v = now;
    if (interpTime(&t)) v += (t.a < 1 ? t.a : 1) * (1000.0 / 30);
    if (now >= lastTick && now - lastTick < 100 && v < last) v = last;      // ticks are 33 or 34 ms
    lastTick = now; last = v;
    return v;
}

// ---- 0x4b4a30: move to a point over a given time ----
struct FlyingCamera {
    void** vt;
    char pad4[0x12c - 4];
    int locked;                                       // +12c
    char pad130[0x2fc - 0x130];
    int from, left;                                   // +2fc time of the last step (0 = no flight), time left
    float dx, dz, endX, endZ;                         // +304 way left, destination
};
static_assert(sizeof(FlyingCamera) == 0x314, "camera layout");
void cameraFlight(void* camera) {
    static FlyingCamera* last; static int from, left; static double exactFrom, exactLeft;
    FlyingCamera* c = (FlyingCamera*)camera;
    if (!c->from) return;
    if (c != last || c->from != from || c->left != left) { last = c; exactFrom = c->from; exactLeft = (unsigned)c->left; }   // a new flight
    double now = flightTime(), dt = now - exactFrom;
    if (dt <= 0) { from = c->from; left = c->left; return; }
    int locked = c->locked;
    c->locked = 0;
    if (dt >= exactLeft) {
        c->from = 0;
        ((void (__fastcall*)(void*, void*, float, float))c->vt[0x28 / 4])(c, 0, c->endX, c->endZ);
        return;
    }
    float part = (float)(dt / exactLeft), mx = c->dx * part, mz = c->dz * part;
    ((void (__fastcall*)(void*, void*, float, float))c->vt[0x98 / 4])(c, 0, mx, mz);
    if (locked) c->locked = 1;
    c->dx -= mx; c->dz -= mz;
    exactFrom = now; exactLeft -= dt;
    from = c->from = (int)now; left = c->left = (int)exactLeft;
}

// ---- 0x43f230: from one camera to another ----
static void __fastcall HBlendCameras(char* view, void*, FlyingCamera* c) {
    if (!view[0x251d]) return;
    c->locked = 0;
    double passed = flightTime() - *(int*)(view + 0x2b98), length = *(unsigned*)(view + 0x2b9c);
    if (passed < 0) passed = 0;
    if (passed > length) {
        ((void (__fastcall*)(void*, void*, void*))at(0x43dad0))(c, 0, view + 0x285c);
        view[0x251d] = 0;
        return;
    }
    if (view[0x2ba0] && view[0x2464]) { view[0x251d] = 0; return; }
    void* mgr = *(void**)at(0x10f4b88);
    ((void (__cdecl*)(void*, int, const void*))(*(void***)mgr)[0xcc / 4])(mgr, *(int*)at(0xac4430), (const void*)at(0x9b2c78));   // cam_LimitsEnable off
    ((void (__fastcall*)(void*, void*, void*, void*, float))at(0x806df0))(c, 0, view + 0x2520, view + 0x285c, length > 0 ? (float)(passed / length) : 1);
    c->locked = 1;
}

// ---- 0x795090: camera recorded in an animation, one key per 33 ms ----
typedef bool (__fastcall *PFNKEY)(void* self, void*, void* anim, int track, int frame, float* pos, float* u, float* v, float* fov, float* zn, float* zf);
static float gPart;                                   // 0..1 between the key asked for and the next one
static bool __fastcall HCameraKey(void* self, void*, void* anim, int track, int frame, float* pos, float* u, float* v, float* fov, float* zn, float* zf) {
    PFNKEY key = (PFNKEY)at(0x802540);
    if (!key(self, 0, anim, track, frame, pos, u, v, fov, zn, zf)) return false;
    if (gPart <= 0) return true;
    CameraKey k[4];                                   // the keys around: before, this, next, after
    for (int i = 0; i < 4; i++)
        if (!key(self, 0, anim, track, frame + i - 1 < 0 ? 0 : frame + i - 1, k[i].pos, k[i].u, k[i].v, &k[i].fov, &k[i].zn, &k[i].zf)) return true;
    CameraKey r;
    if (!blendKeys(&r, k, gPart)) return true;        // a cut
    memcpy(pos, r.pos, 12); memcpy(u, r.u, 12); memcpy(v, r.v, 12); *fov = r.fov;
    return true;
}
static void* __fastcall HAnimatedCamera(int* anim, void*, void* camera) {      // anim[1] = time from its start
    int ms = anim[1];
    double t = (unsigned)ms + (flightTime() - *(int*)(*(char**)at(0xf9b5e8) + 0x4ec));
    int frame = (int)(t / 33);
    anim[1] = frame * 33; gPart = (float)(t / 33 - frame);
    void* r = ((void* (__fastcall*)(void*, void*, void*))at(0x795090))(anim, 0, camera);
    anim[1] = ms; gPart = 0;
    return r;
}
void installCameraFlights() {
    redirectCall(at(0x44391c), at(0x43f230), (void*)HBlendCameras);
    redirectCall(at(0x4438f6), at(0x795090), (void*)HAnimatedCamera);
    redirectCall(at(0x7950c4), at(0x802540), (void*)HCameraKey);
}
