#include "display.h"
#include "cvars.h"
#include "game.h"
#include "hook.h"
#include "monitor.h"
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

static BOOL WINAPI HSetWindowPos(HWND h, HWND after, int x, int y, int w, int t, UINT fl) {
    if (ours(h) && !(fl & (SWP_NOSIZE | SWP_NOMOVE))) {                             // the game passes the logical size
        RECT r; bool window = wantBorderless();
        w = gMode.w; t = gMode.h;
        if (monitorRect(h, window, &r)) {
            x = r.left; y = r.top;
            if (window) { w = r.right - r.left; t = r.bottom - r.top; }
        }
    }
    return SetWindowPos(h, after, x, y, w, t, fl);
}
// 0x6da429: a full-screen game that is not in front minimizes itself after a mode change; a window need not
static HWND WINAPI HForeground() { return wantBorderless() ? gameWindow() : GetForegroundWindow(); }
// 0x8148c0(this, w, h, format): is there such a full-screen mode
static bool __fastcall HModeExists(void* self, void*, int w, int h, int fmt) {
    if (wantBorderless()) return true;
    if (w == gMode.lw && h == gMode.lh) { w = gMode.w; h = gMode.h; }
    if (monitorForModes(false) && gModeSupported && !gModeSupported(w, h)) return false;   // the game asks all monitors together
    return ((bool (__fastcall*)(void*, void*, int, int, int))at(0x8148c0))(self, 0, w, h, fmt);
}

static bool gClipped;
static void releaseCursor() { if (gClipped) { ClipCursor(NULL); gClipped = false; } }
void displayFocus(bool active) { if (!active) releaseCursor(); }
void displayTick() {
    monitorTick();
    HWND h = gameWindow();
    if (!ours(h)) return;
    if (GetForegroundWindow() != h || IsIconic(h)) { releaseCursor(); return; }
    RECT m, r;
    if (wantBorderless() && monitorRect(h, true, &m) && GetWindowRect(h, &r) && !EqualRect(&m, &r)) {      // right after exclusive mode, another monitor chosen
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
    hookImport(at(0x9b1608), "ScreenToClient", (void*)HScreenToClient);
    hookImport(at(0x9b15d4), "ClientToScreen", (void*)HClientToScreen);
    hookImport(at(0x9b15dc), "GetClientRect", (void*)HGetClientRect);
    hookImport(at(0x9b1594), "SetWindowPos", (void*)HSetWindowPos);
    redirectImport(at(0x6d7c1f), at(0x9b1504), (void*)HWrapMetrics);     // GetSystemMetrics
    redirectImport(at(0x6d7c2a), at(0x9b1504), (void*)HWrapMetrics);
    redirectImport(at(0x6d7cb4), at(0x9b15d0), (void*)HWrapCursor);      // SetCursorPos
    redirectImport(at(0x6da427), at(0x9b1640), (void*)HForeground);      // GetForegroundWindow
    redirectCall(at(0x6da14e), at(0x8148c0), (void*)HModeExists);
    redirectCall(at(0x80d7b7), at(0x8148c0), (void*)HModeExists);
}
