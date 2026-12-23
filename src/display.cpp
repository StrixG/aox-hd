#include "display.h"
#include "cvars.h"
#include "game.h"
#include "hook.h"
#include "resolution.h"

// ---- full-screen window ----
// The game always believes it is in exclusive full screen; msaa.cpp turns the device windowed when gfx_Borderless is on.
// The window then covers the monitor, and Present stretches the back buffer if the chosen resolution is smaller.
// ---- mouse ----
// The client area may be larger than the logical mode (interface scale, stretched window), so everything the game reads or
// writes in client coordinates is converted: mouse messages, ScreenToClient / ClientToScreen / GetClientRect (IAT).
static HWND gameWindow() { unsigned char* g = guiManager(); return g ? *(HWND*)(g + 0x24) : 0; }
static bool ours(HWND h) { return h && gMode.lw && h == gameWindow(); }
bool wantBorderless() { return cvarsReady() && cvarBool(&gBorderless); }

static bool clientSize(HWND h, int* w, int* t) {
    RECT r;
    if (!GetClientRect(h, &r) || r.right <= 0 || r.bottom <= 0) return false;      // minimized
    *w = r.right; *t = r.bottom;
    return true;
}
static int floorDiv(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }
static void toGame(HWND h, POINT* p) {
    int w, t; if (!clientSize(h, &w, &t)) return;
    p->x = floorDiv(p->x * gMode.lw, w); p->y = floorDiv(p->y * gMode.lh, t);
}
static void fromGame(HWND h, POINT* p) {                                            // the middle of the logical pixel: converts back to itself
    int w, t; if (!clientSize(h, &w, &t)) return;
    p->x = floorDiv((2 * p->x + 1) * w, 2 * gMode.lw); p->y = floorDiv((2 * p->y + 1) * t, 2 * gMode.lh);
}
LPARAM mouseToGame(HWND h, LPARAM l) {
    if (!ours(h)) return l;
    POINT p = { (short)LOWORD(l), (short)HIWORD(l) };
    toGame(h, &p);
    return MAKELPARAM(p.x, p.y);
}
static BOOL WINAPI HScreenToClient(HWND h, POINT* p) { BOOL r = ScreenToClient(h, p); if (r && ours(h)) toGame(h, p); return r; }
static BOOL WINAPI HClientToScreen(HWND h, POINT* p) { if (ours(h)) fromGame(h, p); return ClientToScreen(h, p); }
static BOOL WINAPI HGetClientRect(HWND h, RECT* r) {
    BOOL ok = GetClientRect(h, r);
    if (ok && ours(h) && r->right > 0) { r->right = gMode.lw; r->bottom = gMode.lh; }
    return ok;
}
// 0x6d7c1d: relative mouse mode, wraps the cursor at the screen edges in client coordinates of the full-screen window
static int WINAPI HWrapMetrics(int i) { return !gMode.lw ? GetSystemMetrics(i) : i == SM_CXSCREEN ? gMode.lw : gMode.lh; }
static BOOL WINAPI HWrapCursor(int x, int y) { POINT p = { x, y }; HClientToScreen(gameWindow(), &p); return SetCursorPos(p.x, p.y); }

static bool monitorRect(HWND h, RECT* r) {
    MONITORINFO mi; mi.cbSize = sizeof mi;
    if (!GetMonitorInfoA(MonitorFromWindow(h, MONITOR_DEFAULTTOPRIMARY), &mi)) return false;
    *r = mi.rcMonitor;
    return true;
}
static BOOL WINAPI HSetWindowPos(HWND h, HWND after, int x, int y, int w, int t, UINT fl) {
    if (ours(h) && !(fl & (SWP_NOSIZE | SWP_NOMOVE))) {                             // the game passes the logical size
        RECT r;
        if (wantBorderless() && monitorRect(h, &r)) { x = r.left; y = r.top; w = r.right - r.left; t = r.bottom - r.top; }
        else { w = gMode.w; t = gMode.h; }
    }
    return SetWindowPos(h, after, x, y, w, t, fl);
}
// 0x6da429: a full-screen game that is not in front minimizes itself after a mode change; a window need not
static HWND WINAPI HForeground() { return wantBorderless() ? gameWindow() : GetForegroundWindow(); }
// 0x8148c0(this, w, h, format): is there such a full-screen mode
static bool __fastcall HModeExists(void* self, void*, int w, int h, int fmt) {
    if (wantBorderless()) return true;
    if (w == gMode.lw && h == gMode.lh) { w = gMode.w; h = gMode.h; }
    return ((bool (__fastcall*)(void*, void*, int, int, int))0x8148c0)(self, 0, w, h, fmt);
}

static bool gClipped;
static void releaseCursor() { if (gClipped) { ClipCursor(NULL); gClipped = false; } }
void displayFocus(bool active) { if (!active) releaseCursor(); }
void displayTick() {
    HWND h = gameWindow();
    if (!ours(h)) return;
    if (GetForegroundWindow() != h || IsIconic(h)) { releaseCursor(); return; }
    RECT m, r;
    if (wantBorderless() && monitorRect(h, &m) && GetWindowRect(h, &r) && !EqualRect(&m, &r)) {      // e.g. right after exclusive mode
        SetWindowLongA(h, GWL_STYLE, (LONG)(WS_POPUP | WS_VISIBLE));
        SetWindowPos(h, HWND_NOTOPMOST, m.left, m.top, m.right - m.left, m.bottom - m.top, SWP_FRAMECHANGED);
    }
    // the cursor stays in the window: on several monitors it would leave at the edge that scrolls the map
    RECT c, now; GetClientRect(h, &c);
    MapWindowPoints(h, NULL, (POINT*)&c, 2);
    if (c.right > c.left && c.bottom > c.top && GetClipCursor(&now) && !EqualRect(&c, &now)) gClipped = ClipCursor(&c) != 0;
}
static void hookImport(unsigned iat, const char* name, void* fn) {
    void* real = (void*)GetProcAddress(GetModuleHandleA("user32.dll"), name);
    patchBytes(iat, &real, &fn, 4);
}
void installDisplay() {
    hookImport(0x9b1608, "ScreenToClient", (void*)HScreenToClient);
    hookImport(0x9b15d4, "ClientToScreen", (void*)HClientToScreen);
    hookImport(0x9b15dc, "GetClientRect", (void*)HGetClientRect);
    hookImport(0x9b1594, "SetWindowPos", (void*)HSetWindowPos);
    static const unsigned char metrics[6] = { 0xff, 0x15, 0x04, 0x15, 0x9b, 0x00 }, setPos[6] = { 0xff, 0x15, 0xd0, 0x15, 0x9b, 0x00 },
                               front[6] = { 0xff, 0x15, 0x40, 0x16, 0x9b, 0x00 };
    patchCall(0x6d7c1f, metrics, 6, (void*)HWrapMetrics);
    patchCall(0x6d7c2a, metrics, 6, (void*)HWrapMetrics);
    patchCall(0x6d7cb4, setPos, 6, (void*)HWrapCursor);
    patchCall(0x6da427, front, 6, (void*)HForeground);
    static const unsigned char mode1[5] = { 0xe8, 0x6d, 0xa7, 0x13, 0x00 }, mode2[5] = { 0xe8, 0x04, 0x71, 0x00, 0x00 };   // call 0x8148c0
    patchCall(0x6da14e, mode1, 5, (void*)HModeExists);
    patchCall(0x80d7b7, mode2, 5, (void*)HModeExists);
}
