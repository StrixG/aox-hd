// ---- render interpolation between GameServer ticks ----
// The simulation runs at g_GameSpeed ticks/s (30); unit matrices and animation frames (keys every 33 ms, integer
// frame index) change only on a tick, while the screen refreshes at 120 Hz. Every mesh goes through one of the
// Mesh::Update(world*, ...) variants each rendered frame (bones are evaluated inside, via 0x7fe320). We remember the
// last two distinct inputs per mesh and render the state between them: world matrix lerp/nlerp, animation via the
// engine's own two-slot blend at mesh+0x428 {animA, frameA, animB, frameB, weight} = {prev, cur, alpha}, restored
// right after the call. Cost: one tick (33 ms) of visual delay. Off: set gfx_Interpolation "0" in Config.con.
// interp_track.cpp  = clock, per-object history ("tracks")
// interp_mesh.cpp   = meshes, scene nodes, bones
// interp_ground.cpp = selection rings and HP bars
#pragma once

struct IE {
    unsigned key; unsigned seen;
    void* mesh; const float* wp;
    float cur[16], prev[16], out[16];        // matrix track
    int mTick, mRt; float lastMove;
    int cA, cF, pA, pF;                      // animation track (slot A of the mesh)
    int aTick, aRt;
    unsigned char hasM, hasPrevM, tele, hasA, hasPrevA, pad[3];
};
struct ITime { int tick; float a; };

extern unsigned gNowMs;                               // GetTickCount() of the current hook call
IE* getIE(const float* wp, void* mesh, int variant);
bool interpTime(ITime* t);                            // false = nothing to interpolate (menus, paused, off)
bool onStack(const void* p);
// the interpolated value (kept in e) or 0 to keep the original
const float* trackMatrix(IE* e, const float* w, const ITime& t);
const float* trackBone(IE* e, const float* w, const ITime& t);   // the same with the blend used for bones (screwMat)
const float* trackVec3(IE* e, const float* v, const ITime& t);
void interpClockFrameBegin();
void interpClockFrameEnd();

void installMeshInterpolation();
void meshInterpFrameEnd();
void installGroundInterpolation();
