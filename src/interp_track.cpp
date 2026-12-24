#include "interp_track.h"
#include "hook.h"
#include "interp_math.h"
#include "interp.h"
#include "cvars.h"
#include <windows.h>
#include <math.h>
#include <string.h>

#define NIE 16384
static IE gIE[NIE];
unsigned gNowMs;
// one entry per (world matrix storage, mesh, pass): the mesh object is shared by all instances of a model and
// re-posed before each instance's Update, the matrix pointer belongs to the instance's scene node
IE* getIE(const float* wp, void* mesh, int variant) {
    unsigned key = ((unsigned)wp * 2654435761u) ^ ((unsigned)mesh * 40503u) ^ (unsigned)variant;
    if (!key) key = 1;
    unsigned h = key >> 18;
    IE* victim = 0;
    for (int i = 0; i < 8; i++) {
        IE* e = &gIE[(h + i) & (NIE - 1)];
        if (e->key == key && e->wp == wp && e->mesh == mesh) return e;
        if (!e->key) { victim = e; break; }
        if (!victim || (int)(e->seen - victim->seen) < 0) victim = e;
    }
    memset(victim, 0, sizeof *victim); victim->key = key; victim->wp = wp; victim->mesh = mesh;
    return victim;
}
static bool interpOn() {
    static unsigned lastMs; static bool on = true;
    if (!cvarsReady()) return false;
    if (gNowMs - lastMs > 250) { lastMs = gNowMs; on = cvarBool(&gInterp); }
    return on;
}
// current tick and the position between it and the next one; false = nothing to interpolate (menus, paused, off)
static bool interpTimeNow(ITime* t) {
    if (!interpOn()) return false;
    char* gs = *(char**)at(0xf9b5e8);
    if (!gs) return false;
    long long period = *(long long*)(gs + 0x4d0), last = *(long long*)(gs + 0x4d8);
    if (period <= 0 || period > 1000000 || !last) return false;
    t->tick = *(int*)(gs + 0x4f0);
    long long now = ((long long (__cdecl*)())at(0x7ee120))();
    t->a = (float)(now - last) / (float)period;
    if (t->a < 0) t->a = 0;
    return true;
}
// Inside the render (0x6da8b0, see HFrame) the tick and the phase are computed once per frame: no clock call per
// mesh, and every object of a frame is drawn at the same phase. Outside it they are computed on the spot.
static bool gInFrame, gFrameOk; static ITime gFrameT;
bool interpTime(ITime* t) {
    if (gInFrame) { *t = gFrameT; return gFrameOk; }
    return interpTimeNow(t);
}
bool onStack(const void* p) { char probe; return (unsigned)((const char*)p - &probe + 0x100000) < 0x200000; }
// Teleport / recycled object: the jump is both much longer than this object's previous step and far beyond what
// moving things in the world normally cover in a tick (running average). A tool swung by an animation can move much
// faster than on the previous tick (slow back-swing, fast strike) but stays within normal world distances.
static float gAvgStep;
static bool isTeleport(float d, float lastMove) {
    if (d <= 1e-4f) return false;
    bool jump = !(lastMove > 0 && d <= 4 * lastMove);
    bool distant = gAvgStep <= 0 || d > 12 * gAvgStep;
    if (!(jump && distant)) gAvgStep = gAvgStep <= 0 ? d : gAvgStep * 0.999f + d * 0.001f;
    return jump && distant;
}
void interpClockFrameBegin() { gNowMs = GetTickCount(); gFrameOk = interpTimeNow(&gFrameT); gInFrame = true; }
void interpClockFrameEnd() { gInFrame = false; }

// Feeds the current value (n floats, position at index pos) to a track; true = render between e->prev and e->cur.
static bool trackAdvance(IE* e, const float* v, int n, int pos, const ITime& t) {
    size_t size = n * sizeof(float);
    if (!e->hasM) { memcpy(e->cur, v, size); e->hasM = 1; e->mTick = t.tick - 1000000; return false; }
    if (memcmp(e->cur, v, size) != 0) {
        if (e->mTick == t.tick) e->mRt = t.tick + 30;   // changes faster than ticks: render-time driven (or already interpolated upstream)
        memcpy(e->prev, e->cur, size); memcpy(e->cur, v, size);
        e->hasPrevM = 1; e->mTick = t.tick;
        const float* c = e->cur + pos; const float* p = e->prev + pos;
        float dx = c[0] - p[0], dy = c[1] - p[1], dz = c[2] - p[2];
        float d = sqrtf(dx*dx + dy*dy + dz*dz);
        // a jump much longer than the previous step is a teleport / a recycled object: show it at once
        e->tele = isTeleport(d, e->lastMove);
        if (d > 1e-4f) e->lastMove = d;
    }
    if (!e->hasPrevM || e->tele) return false;
    if (e->mTick != t.tick) return false;   // stale: did not change on the current tick
    if (t.tick < e->mRt) return false;      // driven by render time
    return t.a < 1;
}
const float* trackMatrix(IE* e, const float* w, const ITime& t) {
    if (!trackAdvance(e, w, 16, 12, t)) return 0;
    lerpMat(e->out, e->prev, e->cur, t.a);
    return e->out;
}
const float* trackBone(IE* e, const float* w, const ITime& t) {
    if (!trackAdvance(e, w, 16, 12, t)) return 0;
    screwMat(e->out, e->prev, e->cur, t.a);
    return e->out;
}
const float* trackVec3(IE* e, const float* v, const ITime& t) {
    if (!trackAdvance(e, v, 3, 0, t)) return 0;
    for (int i = 0; i < 3; i++) e->out[i] = e->prev[i] + (e->cur[i] - e->prev[i]) * t.a;
    return e->out;
}

void installInterpolation() { installMeshInterpolation(); installGroundInterpolation(); }
void interpFrameBegin() { interpClockFrameBegin(); }
void interpFrameEnd() { interpClockFrameEnd(); meshInterpFrameEnd(); }
