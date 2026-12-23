#include "cvars.h"
#include "hook.h"
#include <string.h>

CvarHandle gInterp, gAA, gBorderless, gScale;
static CvarHandle gSkipIntro;                          // ui_SkipIntro: startup logos / intro movies on and off
static const char kSkipIntro[] = "ui_SkipIntro", kInterp[] = "gfx_Interpolation", kAA[] = "gfx_AntiAliasing",
                  kBorderless[] = "gfx_Borderless", kScaleName[] = "ui_Scale";
static volatile bool gReady;
struct StrRef { const char* p; int n; };
typedef void (__fastcall *PFNCTOR)(void* self, void* edx);                                   // 0x43f540 thiscall
typedef void (__fastcall *PFNREGBOOL)(void* self, void* edx, StrRef* name, bool* def, void* cb, int flags); // 0x4423d0 thiscall
typedef void (__fastcall *PFNREGINT)(void* self, void* edx, StrRef* name, int* def, void* cb, int flags); // 0x4639b0 thiscall
static void regBool(CvarHandle* h, const char* name, bool def) {
    StrRef nm = { name, (int)strlen(name) };
    ((PFNCTOR)0x43f540)(h, 0);
    ((PFNREGBOOL)0x4423d0)(h, 0, &nm, &def, 0, 0);
}
static void regInt(CvarHandle* h, const char* name, int def) {
    StrRef nm = { name, (int)strlen(name) };
    ((PFNCTOR)0x43f540)(h, 0);
    ((PFNREGINT)0x4639b0)(h, 0, &nm, &def, 0, 0);
}
// replaces the call at 0x56427a to the ui cvar registration (0x463b50); runs before Config.con is executed
static void __cdecl RegisterUiCvars() {
    ((void (__cdecl*)())0x463b50)();
    regBool(&gSkipIntro, kSkipIntro, true);
    regBool(&gInterp, kInterp, true);
    regInt(&gAA, kAA, 0);
    regBool(&gBorderless, kBorderless, false);
    regInt(&gScale, kScaleName, 0);
    gReady = true;
}
bool cvarsReady() { return gReady; }
bool cvarBool(CvarHandle* h) { return ((bool (__fastcall*)(void*, void*))0x41b390)(h, 0); }
float cvarValue(CvarHandle* h) {
    void* mgr = *(void**)0x10f4b88;
    if (!mgr || !h->id) return 0;
    typedef float (__fastcall *PFNGETF)(void*, void*, int);
    return ((PFNGETF)(*(void***)mgr)[0xbc / 4])(mgr, 0, h->id);
}
void installCvars() {
    static const unsigned char callOrig[5] = { 0xe8, 0xd1, 0xf8, 0xef, 0xff };                          // call 0x463b50
    patchCall(0x56427a, callOrig, 5, (void*)RegisterUiCvars);
    // intro check: mov ecx, 0xac3928 (dead handle) -> mov ecx, &gSkipIntro
    static const unsigned char movOrig[4] = { 0x28, 0x39, 0xac, 0x00 };
    CvarHandle* h = &gSkipIntro; patchBytes(0x56463b, movOrig, &h, 4);
    // undo the old unconditional skip (jmp) if the exe still carries it
    static const unsigned char jmpSkip[6] = { 0xe9, 0x89, 0x00, 0x00, 0x00, 0x90 }, jne[6] = { 0x0f, 0x85, 0x88, 0x00, 0x00, 0x00 };
    if (memcmp((void*)0x56464a, jmpSkip, 6) == 0) patchBytes(0x56464a, 0, jne, 6);   // normally absent: not an error
    // Options screen cvar list: unused slot gfx_MipBiasForUnitPortrait -> ui_SkipIntro (checkbox in Gui\Options.xml)
    const char* oldName = (const char*)0x9ba838; const char* newName = kSkipIntro;
    patchBytes(0xa70b70, &oldName, &newName, 4);
    // second unused slot cam_DynamicCamera -> gfx_AntiAliasing (combo on the Video tab)
    const char* oldName2 = *(const char**)0xa70b34; const char* newName2 = kAA;
    if (oldName2 && !IsBadReadPtr(oldName2, 18) && strcmp(oldName2, "cam_DynamicCamera") == 0) patchBytes(0xa70b34, &oldName2, &newName2, 4);
    // third unused slot cam_StopRotation -> gfx_Interpolation (checkbox on the Video tab)
    const char* oldName3 = (const char*)0x9b6914; const char* newName3 = kInterp;
    patchBytes(0xa70b38, &oldName3, &newName3, 4);
    // ui_FullScreen (the game ignores it) -> gfx_Borderless (checkbox), gfx_FogShader -> ui_Scale (combo), Video tab
    const char* oldName4 = (const char*)0x9b6c54; const char* newName4 = kBorderless;
    patchBytes(0xa70b48, &oldName4, &newName4, 4);
    const char* oldName5 = (const char*)0x9b3b9c; const char* newName5 = kScaleName;
    patchBytes(0xa70b80, &oldName5, &newName5, 4);
}
