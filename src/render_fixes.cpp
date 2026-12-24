#include "render_fixes.h"
#include "hook.h"

// ---- transparent objects flashing opaque (engine bug) ----
// The fog-of-war refresh (0x4e3b10 -> 0x593150, every ~15 ticks) updates the scene nodes with the part mask 0x89: bit
// 0x80 resets the alpha to 1, but bit 4, which applies the invisibility alpha (0x5aa450), is missing. Until the next
// tick a building no worker has reached yet (drawn at 35%) was opaque and cast a full shadow. Same for the remains of
// dead units and cancelled buildings, which dissolve 3..18 s after death: that alpha and the greying of the colour are
// applied by bit 0x20, on top of the base colour set by bit 0x10. Mask -> 0x89 | 4 | 0x10 | 0x20 = 0xbd.
static void patchFogRefresh() {
    static const unsigned char orig[5] = { 0x68, 0x89, 0x00, 0x00, 0x00 }, rep[5] = { 0x68, 0xbd, 0x00, 0x00, 0x00 };   // push mask
    patchBytes(at(0x5931b5), orig, rep, 5);
}
// ---- shadow of a building no worker has reached yet ----
// The game draws such a building through the invisibility path (alpha 0.35, flag 2), and the shadow map caster 0x79dd90
// skips transparent nodes. Present it as opaque for that call only. (Meshes with shadow volumes cast those anyway.)
// Same test as the game's 0x5b5c50: construction component ent+0x118 at 0 percent (+0x64), no builder at work
// (ent+0x148 -> word +0x60).
static bool isIdleSite(const char* node) {
    int id = node ? *(int*)(node + 0x10) : 0;
    const char* base = *(char**)at(0xf7d7c0);
    if (!id || !base) return false;
    const char* ent = base + *(unsigned short*)(node + 0xe) * 0x1e8;
    if (*(int*)(ent + 0x40) != id) return false;
    const char* c = *(char**)(ent + 0x118); const char* b = *(char**)(ent + 0x148);
    return c && b && *(short*)(b + 0x60) == 0 && *(float*)(c + 0x64) == 0.0f;
}
typedef unsigned char (__fastcall *PFNCAST)(void*, void*, char*);
static PFNCAST oCastMap;
static unsigned char __fastcall HCastMap(void* self, void* edx, char* node) {
    if (!isIdleSite(node)) return oCastMap(self, edx, node);
    unsigned char* flags = *(unsigned char**)(node + 0x28) + 0x3d; float* alpha = (float*)(*(char**)(node + 0x28) + 0x54);
    unsigned char f = *flags; float a = *alpha;
    *flags = f & ~2; *alpha = a < 0.35f ? a / 0.35f : 1;      // below 0.35 = dissolving after a cancel: the shadow fades too
    unsigned char r = oCastMap(self, edx, node);
    *flags = f; *alpha = a;
    return r;
}
static void patchSiteShadow() {
    static const unsigned char pMap[] = { 0x81, 0xec, 0xa0, 0x00, 0x00, 0x00 };                         // sub esp,0a0h
    oCastMap = (PFNCAST)hookFn(at(0x79dd90), pMap, sizeof pMap, (void*)HCastMap);
}
void installRenderFixes() { patchFogRefresh(); patchSiteShadow(); }
