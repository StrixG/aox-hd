#include "wheel.h"
#include "hook.h"
#include "game.h"

// ---- mouse wheel scrolls GUI lists (Options hotkey lists, combo box drop-downs, text boxes...) ----
// The GUI desktop *(0xf9a494) keeps the widget under the cursor at +0x669c (parent at widget+0x14, visible byte +0x106).
// Scrollable classes (ItemView 9db760, TextBox-like 9db130, 9dc068) embed a scroll area at +0x108: +0xc = scroll y,
// +0x10 = content height, +0x2c -> view rect {l,t,r,b}; vtable slot 1 = SetScrollY, 0x6eaf40 = update scrollbars.
// The engine's own wheel code (0x6eb300, 40 px per notch) rarely gets the event because the desktop sends wheel
// input to the focused widget, so we handle WM_MOUSEWHEEL in the window procedure ourselves.
static int gWheelAcc;
static bool isScrollable(unsigned char* o) {
    void* vt = *(void**)o;
    return vt == (void*)at(0x9db760) || vt == (void*)at(0x9db130) || vt == (void*)at(0x9dc068);
}
static unsigned char* scrollableUnderCursor() {
    unsigned char* desk = guiManager();
    if (!desk || IsBadReadPtr(desk + 0x669c, 4)) return 0;
    unsigned char* o = *(unsigned char**)(desk + 0x669c);
    for (int depth = 0; o && depth < 16; depth++) {
        if (IsBadReadPtr(o, 0x140)) return 0;
        if (isScrollable(o) && o[0x106]) break;
        o = *(unsigned char**)(o + 0x14);
    }
    return (o && isScrollable(o)) ? o : 0;
}
static void wheelScroll(unsigned char* o, int notches) {
    unsigned char* sa = o + 0x108;
    int* r = *(int**)(sa + 0x2c);
    if (!r || IsBadReadPtr(r, 16)) return;
    int content = *(int*)(sa + 0x10), view = r[3] - r[1], maxY = content - view;
    if (maxY <= 0) return;                                        // the list fits, nothing to scroll
    int y = *(int*)(sa + 0xc) - notches * 0x28;
    if (y < 0) y = 0; if (y > maxY) y = maxY;
    if (y == *(int*)(sa + 0xc)) return;
    void* setY = (*(void***)sa)[1];
    __asm { push y
            mov ecx, sa
            call setY }
    unsigned update = at(0x6eaf40);
    __asm { mov ecx, sa
            call update }
}
// ---- mouse wheel zooms the camera (outside GUI lists) ----
// Camera commands handler 0x460a40(a1, a2, cmd) (cdecl; cmd 5 = ui_CameraZoomIn, 6 = ui_CameraZoomOut) copies the live
// camera (*(0xac3ac8)+0x23d0), calls Zoom 0x4b31a0(+-1.0: adds to the distance offset +0x2f0, clamped so that
// base +0x18 + offset stays in [+0x150, +0x154] while cam_LimitsEnable) and sets it back. The match camera gets only
// 22..28 (set at 0x43f1bd), so we widen the distance limits on the live camera before zooming.
static const float kZoomMin = 16.0f, kZoomMax = 40.0f;           // engine "higher limits" are 12..74
static const int kZoomCallsPerNotch = 2;                          // each call = 1.0 distance unit
static int gZoomAcc;
static void wheelZoom(int notches) {
    unsigned char* mgr = *(unsigned char**)at(0xac3ac8);
    if (!currentMatch() || !mgr || IsBadReadPtr(mgr + 0x23d0, 4)) return;
    unsigned char* cam = *(unsigned char**)(mgr + 0x23d0);
    if (!cam || IsBadWritePtr(cam + 0x150, 8) || *(int*)(cam + 0x12c)) return;
    float* lim = (float*)(cam + 0x150);
    if (lim[0] > kZoomMin) lim[0] = kZoomMin;
    if (lim[1] < kZoomMax) lim[1] = kZoomMax;
    typedef int (__cdecl *PFNCAMCMD)(int, int, int);
    int cmd = notches > 0 ? 5 : 6, n = (notches > 0 ? notches : -notches) * kZoomCallsPerNotch;
    for (int i = 0; i < n; i++) ((PFNCAMCMD)at(0x460a40))(0, 0, cmd);
}
bool onMouseWheel(WPARAM w) {
    if (unsigned char* o = scrollableUnderCursor()) {             // over a list: scroll it, don't zoom the camera
        gWheelAcc += (short)HIWORD(w);
        int n = gWheelAcc / WHEEL_DELTA;
        gWheelAcc -= n * WHEEL_DELTA;
        if (n) wheelScroll(o, n);
        gZoomAcc = 0;
        return true;
    }
    gWheelAcc = 0;
    gZoomAcc += (short)HIWORD(w);                                 // wheel forward = zoom in
    int n = gZoomAcc / WHEEL_DELTA;
    gZoomAcc -= n * WHEEL_DELTA;
    if (n) wheelZoom(n);
    return false;
}
