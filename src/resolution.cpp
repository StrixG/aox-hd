#include "resolution.h"
#include "cvars.h"
#include "game.h"
#include "hook.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// ---- resolution table ----
// The game knows a mode by its width only (helper 0x45fcc0: width -> height), but the ui_Resolution cvar keeps the
// whole text picked in Options ("2560x1080"), so modes of the same width are told apart by that text.
// Sorted by width, then height. The desktop modes of the monitors are added on first use; layouts need at least
// 1280x1024-class space, so only modes >= 1280 wide and >= 1024 high qualify; the GUI MaxSize (mkexe.py) caps them at 8192.
#define MAXRES 48
static int gRes[MAXRES][2] = {
    {800,600}, {1024,768}, {1280,1024}, {1600,1200}, {1680,1050}, {1920,1080}, {1920,1200}, {1920,1440}, {2048,1152},
    {2560,1080}, {2560,1440}, {2560,1600}, {2880,1800}, {3200,1800}, {3440,1440}, {3840,1080}, {3840,1600}, {3840,2160},
    {5120,1440}, {5120,2160}, {5120,2880}, {7680,2160}, {7680,4320} };
static int gResN = 23;
static int gDeskW, gDeskH;
static volatile bool gResReady;
static bool gInstalled;                                 // false in the unit test: no game memory to look at
static Mode gAct;                                       // the mode that is really set, 0 before the first one
static Mode gNext;                                      // the GUI folder is already switched to this one
Mode gMode;
static bool gSetting;                                   // inside the game's mode setup
bool (*gModeSupported)(int w, int h);

static bool known(int w, int h) { for (int i = 0; i < gResN; i++) if (gRes[i][0] == w && gRes[i][1] == h) return true; return false; }
static void addDesktop(const char* device, bool primary) {
    DEVMODEA dm; memset(&dm, 0, sizeof dm); dm.dmSize = sizeof dm;
    if (!EnumDisplaySettingsA(device, ENUM_CURRENT_SETTINGS, &dm)) return;
    int w = (int)dm.dmPelsWidth, h = (int)dm.dmPelsHeight, i;
    if (w < 1280 || h < 1024 || w > 8192 || h > 8192) return;
    if (primary) { gDeskW = w; gDeskH = h; }
    if (known(w, h) || gResN >= MAXRES) return;
    for (i = gResN; i > 0 && (gRes[i - 1][0] > w || (gRes[i - 1][0] == w && gRes[i - 1][1] > h)); i--) { gRes[i][0] = gRes[i - 1][0]; gRes[i][1] = gRes[i - 1][1]; }
    gRes[i][0] = w; gRes[i][1] = h; gResN++;
}
static void initRes() {
    if (gResReady) return;
    addDesktop(NULL, true);
    DISPLAY_DEVICEA dd; dd.cb = sizeof dd;
    for (DWORD i = 0; EnumDisplayDevicesA(NULL, i, &dd, 0); i++)
        if ((dd.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP) && !(dd.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE)) addDesktop(dd.DeviceName, false);
    gResReady = true;
}
// height for a bare width: the desktop mode, else the mode closest to 16:9
static int defaultHeight(int w) {
    if (w == gDeskW) return gDeskH;
    int best = 0;
    for (int i = 0; i < gResN; i++) if (gRes[i][0] == w && (!best || abs(gRes[i][1] * 16 - w * 9) < abs(best * 16 - w * 9))) best = gRes[i][1];
    return best;
}
// ui_Resolution: handle 0xac3a98, manager 0x10f4b88 (slot 0xb8 = get string, thiscall; slot 0xcc = set, cdecl)
static void* cvarMgr() { return gInstalled ? *(void**)at(0x10f4b88) : 0; }
static bool cvarMode(int* w, int* h) {
    void* mgr = cvarMgr(); int id = mgr ? *(int*)at(0xac3a98) : 0;
    if (!id) return false;
    typedef const char* (__fastcall *PFNGETS)(void*, void*, int);
    const char* s = ((PFNGETS)(*(void***)mgr)[0xb8 / 4])(mgr, 0, id);
    return s && sscanf(s, "%dx%d", w, h) == 2 && known(*w, *h);
}
static void setCvar(int id, const char* b) {
    void* mgr = cvarMgr();
    if (!mgr || !id) return;
    void* str;                                          // the engine's refcounted string: 0x4543e0 = from char*, 0x43f980 = release
    ((void (__fastcall*)(void*, void*, const char*))at(0x4543e0))(&str, 0, b);
    ((void (__cdecl*)(void*, int, void*))(*(void***)mgr)[0xcc / 4])(mgr, id, str);
    ((void (__fastcall*)(void*, void*))at(0x43f980))(&str, 0);
}
static void setCvarMode(int w, int h) { char b[32]; sprintf(b, "%dx%d", w, h); setCvar(cvarMgr() ? *(int*)at(0xac3a98) : 0, b); }
// ---- interface scale ----
static const int kScale[] = { 100, 125, 150, 175, 200, 250, 300 };
static const int kScales = sizeof kScale / sizeof *kScale;
static double maxScale(int w, int h) { double a = w / 1280.0, b = h / 1024.0; return a < b ? a : b; }   // layouts need 1280x1024
Mode logicalMode(int w, int h, int step) {
    Mode m = { w, h, w, h };
    if (step <= 0) return m;
    double s = kScale[step < kScales ? step : kScales - 1] / 100.0, top = maxScale(w, h);
    if (s > top) s = top;
    if (s < 1.02) return m;
    m.lw = (int)(w / s + 0.5); m.lh = (int)(h / s + 0.5);
    if (m.lw < 1280) m.lw = 1280;
    if (m.lh < 1024) m.lh = 1024;
    return m;
}
static int scaleStep() { return gInstalled && cvarsReady() ? (int)(cvarValue(&gScale) + 0.5f) : 0; }
static int scaleSteps(int w, int h, char* out, int cap) {     // number of steps possible in this mode and their list
    double top = w ? maxScale(w, h) : 1;
    int n = 0, steps = 0;
    for (int i = 0; i < kScales; i++) {
        bool last = kScale[i] > top * 100 + 0.5;
        int p = last ? (int)(top * 100 + 0.5) : kScale[i];
        if (last && (i == 0 || p < kScale[i - 1] + 4)) break;     // hardly more than the step before
        char b[16]; int k = sprintf(b, "%s%d%%", n ? "&#10;" : "", p);
        if (n + k >= cap) break;
        memcpy(out + n, b, k + 1); n += k; steps++;
        if (last) break;
    }
    if (!n) { strcpy(out, "100%"); steps = 1; }
    return steps;
}
int scaleList(char* out, int cap) { scaleSteps(gAct.w, gAct.h, out, cap); return (int)strlen(out); }
// a value left from a larger resolution would select nothing in the Options list
static void limitScale(int w, int h) {
    char list[128]; int n = scaleSteps(w, h, list, sizeof list);
    if (!gInstalled || !cvarsReady() || (int)(cvarValue(&gScale) + 0.5f) < n) return;
    char b[8]; sprintf(b, "%d", n - 1); setCvar(gScale.id, b);
}
extern "C" int __cdecl ResHeight(int w) {
    initRes();
    int cw, ch;
    if (!gSetting) {                                    // the cvar may already hold the next mode
        if (w && w == gNext.lw) return gNext.lh;
        if (w && w == gAct.lw) return gAct.lh;
    }
    if (cvarMode(&cw, &ch) && cw == w) return ch;
    if (w && w == gNext.lw) return gNext.lh;
    return defaultHeight(w);
}
// replaces Exigo's width->height helper at 0x45fcc0 (cdecl, result in eax, keeps edx like the original)
static __declspec(naked) void ResHeightStub() {
    __asm { push edx
            push dword ptr [esp + 8]
            call ResHeight
            add esp, 4
            pop edx
            ret }
}
// 0x461150 = set the display mode from the cvars, returns success in al. When the new mode is refused, the previous one
// is put back (cvar, GUI folder of the VFS, device), otherwise the next start would fall back to 1024x768.
static bool setMode(int w) {
    gSetting = true;
    bool ok = ((bool (__cdecl*)(int))at(0x461150))(w);
    gSetting = false;
    if (ok) gAct = gNext = gMode;
    return ok;
}
// 0x4eb800(VFS, width) = switch the GUI folder "gui\<width>\", called with the cvar's width right before the mode change
static void __fastcall HSetGuiWidth(void* vfs, void*, int w) {
    int cw, ch;
    if (cvarMode(&cw, &ch) && cw == w) { gNext = logicalMode(cw, ch, scaleStep()); w = gNext.lw; }
    ((void (__fastcall*)(void*, void*, int))at(0x4eb800))(vfs, 0, w);
}
// 0x6dae50(width, height, fullscreen...) = GUI size, window and device; called by 0x461150 with the real mode
static int __cdecl HSetVideoMode(int w, int h, int full, int a, int b, int c, int d) {
    gMode = logicalMode(w, h, scaleStep());
    return ((int (__cdecl*)(int, int, int, int, int, int, int))at(0x6dae50))(gMode.lw, gMode.lh, full, a, b, c, d);
}
static bool __cdecl HSetMode(int w) {
    if (setMode(w)) return true;
    if (!gAct.w) return false;                          // at start-up the game has its own fallback
    setCvarMode(gAct.w, gAct.h);
    HSetGuiWidth((void*)at(0xecb9ac), 0, gAct.w);
    return setMode(w);
}
// The game re-creates the mode when the cvar's width differs from the current one (0x460810): report a mismatch
// for another height or scale, too.
static int __cdecl HCurrentWidth() {
    int w = ((int (__cdecl*)())at(0x460810))(), cw, ch;
    if (!cvarMode(&cw, &ch)) return w;
    limitScale(cw, ch);
    Mode m = logicalMode(cw, ch, scaleStep());
    return memcmp(&m, &gAct, sizeof m) == 0 ? cw : -1;
}
void installResolution() {
    static const unsigned char orig[] = { 0x8b, 0x4c, 0x24, 0x04, 0x33, 0xc0 };                         // mov ecx,[esp+4]; xor eax,eax
    if (!patchJump(at(0x45fcc0), orig, sizeof orig, (void*)ResHeightStub)) return;
    redirectCall(at(0x5645ae), at(0x461150), (void*)HSetMode);  // start-up
    redirectCall(at(0x564723), at(0x461150), (void*)HSetMode);  // main loop, mode changed
    redirectCall(at(0x564f3f), at(0x461150), (void*)HSetMode);
    redirectCall(at(0x461255), at(0x6dae50), (void*)HSetVideoMode);
    redirectCall(at(0x5645a2), at(0x4eb800), (void*)HSetGuiWidth);
    redirectCall(at(0x564717), at(0x4eb800), (void*)HSetGuiWidth);
    redirectCall(at(0x564f33), at(0x4eb800), (void*)HSetGuiWidth);
    redirectCall(at(0x49385b), at(0x460810), (void*)HCurrentWidth);   // Options applied
    redirectCall(at(0x43a304), at(0x460810), (void*)HCurrentWidth);   // profile's Config.con loaded
    gInstalled = true;
}
// "1280x1024&#10;1920x1080..." for the Options resolution combo: modes from 1280 up that the adapter can set
// (the game refuses the others) and the current one
int resList(char* out, int cap) {
    int n = 0;
    initRes();
    for (int i = 0; i < gResN; i++) {
        int w = gRes[i][0], h = gRes[i][1];
        if (w < 1280 || (gModeSupported && !gModeSupported(w, h) && !(w == gAct.w && h == gAct.h))) continue;
        char b[40]; int k = sprintf(b, "%s%dx%d", n ? "&#10;" : "", w, h);
        if (n + k >= cap) break;
        memcpy(out + n, b, k); n += k;
    }
    return n;
}
