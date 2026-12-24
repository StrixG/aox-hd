#include "interp_track.h"
#include "hook.h"
#include <windows.h>

// ---- selection rings ----
// 0x7977a0 (thiscall, 5 args) draws a unit's selection ring as a ground decal at the vec3 it is given: the scene
// node's position (node+0xc8), set once per tick. It only reads x,y,z from it, so it gets an interpolated copy.
// (Writing interpolated values into the nodes themselves made things worse: render code updates node data too.)
typedef void (__fastcall *PFNRING)(void*, void*, const float*, DWORD, DWORD, DWORD, DWORD);
static PFNRING oRing;
static void __fastcall HRing(void* self, void* edx, const float* pos, DWORD a, DWORD b, DWORD c, DWORD d) {
    gNowMs = GetTickCount();
    ITime t;
    if (pos && !onStack(pos) && interpTime(&t)) {
        IE* e = getIE(pos, 0, 10);
        e->seen = gNowMs;
        const float* p = trackVec3(e, pos, t);
        if (p) pos = p;
    }
    oRing(self, edx, pos, a, b, c, d);
}
// ---- HP bars ----
// 0x799ac0 draws a unit's HP bar; it reads the node position exactly once (799f6c: mov edx,[esp+11ch]; add edx,0c8h)
// and works from a copy. Those 13 bytes become a call that returns the interpolated position in edx (same track as
// the selection ring). eax/ecx/edx are dead there and the x87 stack is empty.
extern "C" const float* __cdecl HpPos(char* node) {
    const float* pos = (const float*)(node + 0xc8);
    gNowMs = GetTickCount();
    ITime t;
    if (!interpTime(&t)) return pos;
    IE* e = getIE(pos, 0, 10);
    e->seen = gNowMs;
    const float* p = trackVec3(e, pos, t);
    return p ? p : pos;
}
static __declspec(naked) void HpPosStub() {
    __asm { push dword ptr [esp + 0x120]      // the caller's [esp+11ch] (node), +4 for our return address
            call HpPos
            add esp, 4
            mov edx, eax
            ret }
}
void installGroundInterpolation() {
    static const unsigned char pRing[] = { 0x8b, 0x44, 0x24, 0x14, 0x85, 0xc0 };                       // mov eax,[esp+14h]; test eax,eax
    oRing = (PFNRING)hookFn(at(0x7977a0), pRing, sizeof pRing, (void*)HRing);
    static const unsigned char pHp[13] = { 0x8b, 0x94, 0x24, 0x1c, 0x01, 0x00, 0x00, 0x81, 0xc2, 0xc8, 0x00, 0x00, 0x00 };
    patchCall(at(0x799f6c), pHp, sizeof pHp, (void*)HpPosStub);
}
