#include "interp_track.h"
#include "interp_math.h"
#include "hook.h"
#include <windows.h>
#include <string.h>

struct ISave { int* st; int v[5]; int* t294; int v294; };
// The blended pose stays on the (shared) mesh after its Update: things drawn right after it that hang on its
// skeleton (a peasant's pickaxe is a separate mesh posed from the owner's bones) must see the same pose. The true
// state goes back before the next SetAnimA/SetAnimB or Update of that mesh, and at the end of the frame - only if
// the fields still hold what we wrote.
struct Pend { int* st; int saved[5]; int applied[5]; };
#define NPEND 8192
static Pend gPend[NPEND]; static int gPendN;
static unsigned short gPendUsed[NPEND];                       // slots taken this frame (cleared at frame end)
static Pend* pendFind(int* st) {
    unsigned h = ((unsigned)st >> 3) * 2654435761u >> 19;
    for (int i = 0; i < 32; i++) { Pend* p = &gPend[(h + i) & (NPEND - 1)]; if (p->st == st || !p->st) return p; }
    return 0;
}
static void pendRestore(int* st) {
    Pend* p = pendFind(st);
    if (!p || p->st != st) return;
    if (memcmp(st, p->applied, 20) == 0) memcpy(st, p->saved, 20);
    // remove with backward-shift-free tombstone: mark as "restored" by keeping key but zeroed applied
    memset(p->applied, 0xff, 20); p->applied[0] = 0x7fffffff;
}
static bool pendAdd(int* st, const int* saved) {
    Pend* p = pendFind(st);
    if (!p) return false;
    if (!p->st) gPendUsed[gPendN++] = (unsigned short)(p - gPend);
    p->st = st; memcpy(p->saved, saved, 20); memcpy(p->applied, st, 20);
    return true;
}
static void pendRestoreAll() {
    for (int i = 0; i < gPendN; i++) {
        Pend* p = &gPend[gPendUsed[i]];
        if (p->st && memcmp(p->st, p->applied, 20) == 0) memcpy(p->st, p->saved, 20);
        p->st = 0;
    }
    gPendN = 0;
}
// ---- per-frame nodes ----
// Building ghosts (at the cursor and at the ordered spot until the worker gets there) and order markers are scene nodes
// that the game allocates anew every frame (0x591ad0 -> init 0x59b110) and frees on the next one. Their addresses are
// shuffled by the heap, so a track keyed by the matrix address mixes up different ghosts of one model and draws them
// (most visibly their stencil shadows) somewhere in between. The nodes made for the current frame are listed here:
// their matrix is used as is, the animation track is keyed by the position instead of the address.
#define NTEMP 512
static const char* gTemp[NTEMP]; static unsigned gTempN;      // emptied at frame end
static void __cdecl tempNodeAdd(const char* node) { if (gTempN < NTEMP) gTemp[gTempN++] = node; }
static bool isTempNode(const float* w) {
    const char* node = (const char*)w - 0xf8;
    for (unsigned i = 0; i < gTempN; i++) if (gTemp[i] == node) return true;
    return false;
}
static const float* posKey(const float* w) {
    const unsigned* u = (const unsigned*)w;
    return (const float*)((u[12] * 2654435761u ^ u[13] * 40503u ^ u[14] * 2246822519u) | 1);   // odd: never a real matrix address
}
static void* oTempInit;
static __declspec(naked) void TempInitStub() {                // 0x59b110: thiscall, node in ecx, 10 stack args left untouched
    __asm {
        push ecx
        push ecx
        call tempNodeAdd
        add esp, 4
        pop ecx
        jmp dword ptr [oTempInit]
    }
}
struct OutRec { const float* out; void* part; };
#define NOUT 64
static OutRec gOut[NOUT]; static int gOutN;                   // recent 0x7976d0 results: buffer -> scene part
static const float* interpBegin(void* mesh, int variant, const float* w, ISave* sv) {
    sv->st = 0; sv->t294 = 0;
    gNowMs = GetTickCount();
    ITime t;
    if (!w || !interpTime(&t)) return w;
    // a matrix in a stack temporary has no identity across frames; if 0x7976d0 just built it (part.local * node.world,
    // the node already interpolated there) the scene part identifies the instance: keep the animation track on it
    bool tmp = onStack(w);
    IE* e;
    if (tmp) {
        void* part = 0;
        for (int i = 0; i < NOUT; i++) { int k = (gOutN - 1 - i) & (NOUT - 1); if (gOut[k].out == w) { part = gOut[k].part; break; } }
        if (!part) return w;
        e = getIE((const float*)part, mesh, variant + 4);
    } else if (isTempNode(w)) {
        tmp = true;                         // no matrix track, animation only
        e = getIE(posKey(w), mesh, variant + 12);
    } else e = getIE(w, mesh, variant);
    e->seen = gNowMs;
    char* mb = (char*)mesh;
    int* st = (int*)(mb + 0x428);
    pendRestore(st);
    // second mesh kind (mesh+0x294, e.g. tools in a peasant's hands): SetAnimA -> 0x818fe0 -> 0x836630 stores the
    // key in sub+0x210 and, in time mode (sub+0x15c != 0), the time sub+0x10 = key * 33.33 ms, which the evaluation
    // reads (0x836ccd). Feed it the blended time for this call, like the skeletal pose of the body it belongs to.
    char* m294 = *(char**)(mb + 0x294);
    if (m294) {
        char* sub = *(char**)(m294 + 4);
        if (sub && *(int*)(sub + 0x15c)) {
            int f = *(int*)(sub + 0x14);
            if (!e->hasA) { e->cA = -2; e->cF = f; e->hasA = 1; e->aTick = t.tick - 1000000; }
            else if (e->cF != f) {
                if (e->aTick == t.tick) e->aRt = t.tick + 30;
                e->pA = e->cA; e->pF = e->cF; e->cA = -2; e->cF = f;
                e->hasPrevA = 1; e->aTick = t.tick;
            }
            int d = e->cF - e->pF;
            if (e->hasPrevA && e->aTick == t.tick && t.tick >= e->aRt && t.a < 1 && e->pA == -2 && d >= 1 && d <= 3) {
                sv->t294 = (int*)(sub + 0x10); sv->v294 = *sv->t294;
                *sv->t294 = (int)((e->pF + d * t.a) * 33.333333f + 0.5f);
            }
        }
        if (tmp) return w;
        const float* m = trackMatrix(e, w, t);
        return m ? m : w;
    }
    // animation track
    if (!e->hasA) { e->cA = st[0]; e->cF = st[1]; e->hasA = 1; e->aTick = t.tick - 1000000; }
    else if (e->cA != st[0] || e->cF != st[1]) {
        if (e->aTick == t.tick) e->aRt = t.tick + 30;
        e->pA = e->cA; e->pF = e->cF; e->cA = st[0]; e->cF = st[1];
        e->hasPrevA = 1; e->aTick = t.tick;
    }
    char* tab = *(char**)(mb + 0x518);
    if (e->hasPrevA && e->aTick == t.tick && t.tick >= e->aRt && t.a < 1 &&
        *(int*)(mb + 0x294) == 0 && tab && st[2] < 0 && e->pA == e->cA && e->cA >= 0) {
        // plain playback of one skeletal animation (slot B free, frame moved 1..3 keys forward): blend prev -> cur key
        int n = *(int*)(tab + e->cA * 64 + 0x38);
        int d = e->cF - e->pF; if (d < 0) d += n;
        if (n > 1 && d >= 1 && d <= 3 && e->pF >= 0 && e->pF < n && e->cF >= 0 && e->cF < n) {
            sv->st = st; memcpy(sv->v, st, 20);
            st[0] = e->pA; st[1] = e->pF; st[2] = e->cA; st[3] = e->cF; *(float*)&st[4] = t.a;
            // Skinned sub-meshes (mesh+0x70, stride 0x20, def = slot+0x18, bones def+0x68) take their bone palette from
            // slot+0x14, computed by SetAnimA from the TRUE key (0x7f84d0); the draw (0x7f8bd0) only uploads it, so it
            // is recomputed here from the blended state (the blend itself happens in HBone, in model space).
            int na = *(int*)(mb + 0x74);
            char* slots = *(char**)(mb + 0x70);
            if (slots && na > 0 && na < 64)
                for (int k = 0; k < na; k++) {
                    char* slot = slots + k * 0x20;
                    char* def = *(char**)(slot + 0x18);
                    if (def && *(int*)(def + 0x68) > 0 && *(char**)(slot + 0x14))
                        ((void (__fastcall*)(void*, void*, void*, int))at(0x7f84d0))(mesh, 0, slot, e->cF);
                }
        }
    }
    if (tmp) return w;
    const float* m = trackMatrix(e, w, t);
    return m ? m : w;
}
// 0x7976d0 (thiscall, 3 args): out = part.local(+0x18) * node.world(+0xf8); the scene node's world matrix is where a
// unit's position lives (set once per tick), the product goes to a per-frame buffer. The function reads nothing else
// from the node, so the interpolated matrix is handed over as a fake node pointer (matrix - 0xf8).
typedef void (__fastcall *PFNNODEMUL)(void*, void*, float*, char*, void*);
static PFNNODEMUL oNodeMul;
static void __fastcall HNodeMul(void* self, void* edx, float* out, char* node, void* part) {
    gNowMs = GetTickCount();
    ITime t;
    float* pl = 0; float savedLocal[16];
    if (node && !isTempNode((const float*)(node + 0xf8)) && interpTime(&t)) {
        const float* w = (const float*)(node + 0xf8);
        IE* e = getIE(w, 0, 7);
        e->seen = gNowMs;
        const float* m = trackMatrix(e, w, t);
        if (m) node = (char*)m - 0xf8;
        // the part's local matrix: for tools / weapons it is the hand bone of the current key, rewritten once per
        // tick; blend it like the body's pose and put it in place only for the duration of this call
        if (part) {
            float* local = (float*)((char*)part + 0x18);
            IE* el = getIE(local, part, 11);
            el->seen = gNowMs;
            const float* ml = trackBone(el, local, t);
            if (ml) { memcpy(savedLocal, local, 64); memcpy(local, ml, 64); pl = local; }
        }
    }
    gOut[gOutN & (NOUT - 1)].out = out; gOut[gOutN & (NOUT - 1)].part = part; gOutN++;
    oNodeMul(self, edx, out, node, part);
    if (pl) memcpy(pl, savedLocal, 64);
}
static void interpEnd(ISave* sv) { if (sv->st && !pendAdd(sv->st, sv->v)) memcpy(sv->st, sv->v, 20); if (sv->t294) *sv->t294 = sv->v294; }

typedef void (__fastcall *PFNUPD4)(void*, void*, const float*, DWORD, DWORD, DWORD);
typedef void (__fastcall *PFNUPD3)(void*, void*, const float*, DWORD, DWORD);
typedef void (__fastcall *PFNUPD2)(void*, void*, const float*, DWORD);
static PFNUPD4 oUpd970; static PFNUPD2 oUpdC40, oUpd8F0; static PFNUPD3 oUpdAD0;
static void __fastcall HUpd970(void* m, void* edx, const float* w, DWORD a, DWORD b, DWORD c) {   // 0x803970 main pass
    ISave sv; const float* w2 = interpBegin(m, 0, w, &sv); oUpd970(m, edx, w2, a, b, c); interpEnd(&sv);
}
static void __fastcall HUpdC40(void* m, void* edx, const float* w, DWORD a) {                     // 0x803c40
    ISave sv; const float* w2 = interpBegin(m, 1, w, &sv); oUpdC40(m, edx, w2, a); interpEnd(&sv);
}
static void __fastcall HUpdAD0(void* m, void* edx, const float* w, DWORD a, DWORD b) {            // 0x802ad0
    ISave sv; const float* w2 = interpBegin(m, 2, w, &sv); oUpdAD0(m, edx, w2, a, b); interpEnd(&sv);
}
static void __fastcall HUpd8F0(void* m, void* edx, const float* w, DWORD a) {                     // 0x8028f0
    ISave sv; const float* w2 = interpBegin(m, 3, w, &sv); oUpd8F0(m, edx, w2, a); interpEnd(&sv);
}
typedef void (__fastcall *PFNSETA)(void*, void*, int, int, int);
static PFNSETA oSetA;
static void __fastcall HSetA(void* mesh, void* edx, int anim, int frame, int p) {
    pendRestore((int*)((char*)mesh + 0x428));
    oSetA(mesh, edx, anim, frame, p);
}
typedef void (__fastcall *PFNSETB)(void*, void*, int, int, int);
static PFNSETB oSetB;
static void __fastcall HSetB(void* mesh, void* edx, int anim, int frame, int w) {
    pendRestore((int*)((char*)mesh + 0x428));
    oSetB(mesh, edx, anim, frame, w);
}
typedef void* (__fastcall *PFNBONE)(void*, void*, int*, int);
static PFNBONE oBone;
// 0x81b210 (thiscall on mesh+0x518: st*, bone) returns the bone's matrix, evaluating parents recursively. The engine
// blends the two slots of st key by key in each bone's LOCAL space, so a separately keyed bone (a peasant's pickaxe)
// travels on a chord while the arm chain swings on an arc. At the top level of a call with both slots active the bone
// is evaluated for slot A alone and slot B alone and the results are blended as screw motions instead: things attached
// to each other at both keys stay attached at any weight, even if their pivots are apart (separate rotation + position
// blending drifts by pivot distance * (1 - cos(half the turn)): the pickaxe left the hands in a fast swing).
static int gBoneDepth;
static float gBoneOut[64][16]; static unsigned gBoneOutN;
static void* __fastcall HBone(void* anims, void* edx, int* st, int bone) {
    float w = *(float*)&st[4];
    if (gBoneDepth == 0 && st[2] >= 0 && w > 0.0f && w < 1.0f) {
        int sa[5] = { st[0], st[1], -1, 0, 0 }, sb[5] = { st[2], st[3], -1, 0, 0 };
        float A[16], Bm[16];
        gBoneDepth++;
        memcpy(A, oBone(anims, edx, sa, bone), 64);
        memcpy(Bm, oBone(anims, edx, sb, bone), 64);
        gBoneDepth--;
        float* out = gBoneOut[gBoneOutN++ & 63];
        screwMat(out, A, Bm, w);
        return out;
    }
    gBoneDepth++;
    void* r = oBone(anims, edx, st, bone);
    gBoneDepth--;
    return r;
}
void meshInterpFrameEnd() { pendRestoreAll(); gTempN = 0; }
void installMeshInterpolation() {
    static const unsigned char p970[] = { 0x83, 0xec, 0x40, 0x53, 0x8b, 0xd9 };                         // sub esp,40h; push ebx; mov ebx,ecx
    static const unsigned char pC40[] = { 0x53, 0x56, 0x8b, 0xf1, 0x8a, 0x86, 0x7d, 0x04, 0x00, 0x00 };  // push ebx; push esi; mov esi,ecx; mov al,[esi+47dh]
    static const unsigned char p8F0[] = { 0x83, 0xec, 0x4c, 0x53, 0x56, 0x8b, 0xf1 };                   // sub esp,4ch; push ebx; push esi; mov esi,ecx
    oUpd970 = (PFNUPD4)hookFn(at(0x803970), p970, sizeof p970, (void*)HUpd970);
    oUpdC40 = (PFNUPD2)hookFn(at(0x803c40), pC40, sizeof pC40, (void*)HUpdC40);
    oUpdAD0 = (PFNUPD3)hookFn(at(0x802ad0), pC40, sizeof pC40, (void*)HUpdAD0);
    oUpd8F0 = (PFNUPD2)hookFn(at(0x8028f0), p8F0, sizeof p8F0, (void*)HUpd8F0);
    static const unsigned char pMul[] = { 0x8b, 0x44, 0x24, 0x08, 0x83, 0xec, 0x40 };                   // mov eax,[esp+8]; sub esp,40h
    oNodeMul = (PFNNODEMUL)hookFn(at(0x7976d0), pMul, sizeof pMul, (void*)HNodeMul);
    static const unsigned char pTemp[] = { 0x8a, 0x54, 0x24, 0x24, 0x83, 0xec, 0x0c };                   // mov dl,[esp+24h]; sub esp,0ch
    oTempInit = hookFn(at(0x59b110), pTemp, sizeof pTemp, (void*)TempInitStub);
    static const unsigned char pBone[] = { 0x81, 0xec, 0x80, 0x00, 0x00, 0x00, 0x53 };              // sub esp,80h; push ebx
    oBone = (PFNBONE)hookFn(at(0x81b210), pBone, sizeof pBone, (void*)HBone);
    static const unsigned char pSetA[] = { 0x56, 0x8b, 0xf1, 0x8a, 0x86, 0x7d, 0x04, 0x00, 0x00 };       // push esi; mov esi,ecx; mov al,[esi+47dh]
    oSetA = (PFNSETA)hookFn(at(0x803840), pSetA, sizeof pSetA, (void*)HSetA);
    static const unsigned char pSetB[] = { 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x0c };                       // push esi; push edi; mov edi,[esp+0ch]
    oSetB = (PFNSETB)hookFn(at(0x8036a0), pSetB, sizeof pSetB, (void*)HSetB);
}
