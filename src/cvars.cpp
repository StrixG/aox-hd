#include "cvars.h"
#include "hook.h"
#include <string.h>

CvarHandle gInterp, gAA, gBorderless, gScale, gMoveSway, gMonitor, gLanguage;
static CvarHandle gSkipIntro;                          // ui_SkipIntro: startup logos / intro movies on and off
static const char kSkipIntro[] = "ui_SkipIntro", kInterp[] = "gfx_Interpolation", kAA[] = "gfx_AntiAliasing",
                  kBorderless[] = "gfx_Borderless", kScaleName[] = "ui_Scale", kMoveSway[] = "cam_MoveSway", kMonitor[] = "gfx_Monitor", kLanguage[] = "ui_Language";
static volatile bool gReady;
struct StrRef { const char* p; int n; };
typedef void (__fastcall *PFNCTOR)(void* self, void* edx);                                   // 0x43f540 thiscall
typedef void (__fastcall *PFNREGBOOL)(void* self, void* edx, StrRef* name, bool* def, void* cb, int flags); // 0x4423d0 thiscall
typedef void (__fastcall *PFNREGINT)(void* self, void* edx, StrRef* name, int* def, void* cb, int flags); // 0x4639b0 thiscall
static void regBool(CvarHandle* h, const char* name, bool def) {
    StrRef nm = { name, (int)strlen(name) };
    ((PFNCTOR)at(0x43f540))(h, 0);
    ((PFNREGBOOL)at(0x4423d0))(h, 0, &nm, &def, 0, 0);
}
static void regInt(CvarHandle* h, const char* name, int def) {
    StrRef nm = { name, (int)strlen(name) };
    ((PFNCTOR)at(0x43f540))(h, 0);
    ((PFNREGINT)at(0x4639b0))(h, 0, &nm, &def, 0, 0);
}
// replaces the call at 0x56427a to the ui cvar registration (0x463b50); runs before Config.con is executed
static void __cdecl RegisterUiCvars() {
    ((void (__cdecl*)())at(0x463b50))();
    regBool(&gSkipIntro, kSkipIntro, true);
    regBool(&gInterp, kInterp, true);
    regInt(&gAA, kAA, 0);
    regBool(&gBorderless, kBorderless, false);
    regInt(&gScale, kScaleName, 0);
    regBool(&gMoveSway, kMoveSway, true);
    regInt(&gMonitor, kMonitor, 0);
    regInt(&gLanguage, kLanguage, 0);
    gReady = true;
}
bool cvarsReady() { return gReady; }
bool cvarBool(CvarHandle* h) { return ((bool (__fastcall*)(void*, void*))at(0x41b390))(h, 0); }
float cvarValue(CvarHandle* h) {
    void* mgr = *(void**)at(0x10f4b88);
    if (!mgr || !h->id) return 0;
    typedef float (__fastcall *PFNGETF)(void*, void*, int);
    return ((PFNGETF)(*(void***)mgr)[0xbc / 4])(mgr, 0, h->id);
}
// The Options window has two arrays of 36 items: cvar names (0xa70b30) and the controls of the same names (0xac3b70), filled by
// 0x493490, read by 0x491910 (apply) and 0x488eb0 (show). There are no unused names left, so both are moved here with room for more.
static void extendOptions() {
    enum { OLD = 36, MORE = 2, ALL = OLD + MORE };
    static const char* names[ALL]; static void* controls[ALL];
    static const char* const more[MORE] = { kMonitor, kLanguage };
    const unsigned n = at(0xa70b30), c = at(0xac3b70);
    struct Ref { unsigned va; int len; unsigned char code[3]; unsigned old, now; } refs[] = {
        { at(0x491970), 2, { 0x8b, 0x83 }, n, (unsigned)names },                 // mov eax,[ebx+names]
        { at(0x493750), 3, { 0x8b, 0x14, 0x9d }, n, (unsigned)names },           // mov edx,[ebx*4+names]
        { at(0x488ecb), 1, { 0xbf }, c, (unsigned)controls },                    // mov edi,controls
        { at(0x491a02), 2, { 0x8b, 0xb3 }, c, (unsigned)controls },              // mov esi,[ebx+controls]
        { at(0x493765), 3, { 0x89, 0x3c, 0x9d }, c, (unsigned)controls },        // mov [ebx*4+controls],edi
        { at(0x488f49), 2, { 0x81, 0xff }, c + OLD * 4, (unsigned)(controls + ALL) },      // cmp edi,end
        { at(0x491b08), 2, { 0x81, 0xfb }, OLD * 4, ALL * 4 } };                 // cmp ebx,size
    static const unsigned char count[3] = { 0x83, 0xfb, OLD }, newCount[3] = { 0x83, 0xfb, ALL };                 // cmp ebx,count
    for (auto& r : refs) if (memcmp((void*)r.va, r.code, r.len) || *(unsigned*)(r.va + r.len) != r.old) { logLine("Options: unexpected code at 0x%x, no new items", r.va); return; }
    if (!patchBytes(at(0x4937f4), count, newCount, 3)) return;                   // all or nothing
    memcpy(names, (void*)n, OLD * 4); memcpy(names + OLD, more, sizeof more);
    for (auto& r : refs) patchBytes(r.va + r.len, &r.old, &r.now, 4);
}
void installCvars() {
    redirectCall(at(0x56427a), at(0x463b50), (void*)RegisterUiCvars);
    // intro check: mov ecx, 0xac3928 (dead handle) -> mov ecx, &gSkipIntro
    unsigned oldHandle = at(0xac3928); CvarHandle* h = &gSkipIntro; patchBytes(at(0x56463b), &oldHandle, &h, 4);
    // undo the old unconditional skip (jmp) if the exe still carries it
    static const unsigned char jmpSkip[6] = { 0xe9, 0x89, 0x00, 0x00, 0x00, 0x90 }, jne[6] = { 0x0f, 0x85, 0x88, 0x00, 0x00, 0x00 };
    if (memcmp((void*)at(0x56464a), jmpSkip, 6) == 0) patchBytes(at(0x56464a), 0, jne, 6);   // normally absent: not an error
    // Options screen cvar list: unused slot gfx_MipBiasForUnitPortrait -> ui_SkipIntro (checkbox in Gui\Options.xml)
    const char* oldName = (const char*)at(0x9ba838); const char* newName = kSkipIntro;
    patchBytes(at(0xa70b70), &oldName, &newName, 4);
    // second unused slot cam_DynamicCamera -> gfx_AntiAliasing (combo on the Video tab)
    const char* oldName2 = *(const char**)at(0xa70b34); const char* newName2 = kAA;
    if (oldName2 && !IsBadReadPtr(oldName2, 18) && strcmp(oldName2, "cam_DynamicCamera") == 0) patchBytes(at(0xa70b34), &oldName2, &newName2, 4);
    // third unused slot cam_StopRotation -> gfx_Interpolation (checkbox on the Video tab)
    const char* oldName3 = (const char*)at(0x9b6914); const char* newName3 = kInterp;
    patchBytes(at(0xa70b38), &oldName3, &newName3, 4);
    // ui_FullScreen (the game ignores it) -> gfx_Borderless (checkbox), gfx_FogShader -> ui_Scale (combo), Video tab
    const char* oldName4 = (const char*)at(0x9b6c54); const char* newName4 = kBorderless;
    patchBytes(at(0xa70b48), &oldName4, &newName4, 4);
    const char* oldName5 = (const char*)at(0x9b3b9c); const char* newName5 = kScaleName;
    patchBytes(at(0xa70b80), &oldName5, &newName5, 4);
    // gfx_Shadow (no such cvar, its checkbox is hidden) -> cam_MoveSway (checkbox on the Video tab)
    const char* oldName6 = *(const char**)at(0xa70b74); const char* newName6 = kMoveSway;
    if (oldName6 && !IsBadReadPtr(oldName6, 11) && strcmp(oldName6, "gfx_Shadow") == 0) patchBytes(at(0xa70b74), &oldName6, &newName6, 4);
    extendOptions();                                      // last: copies the names
}
