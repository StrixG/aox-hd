#include "window.h"
#include "close_confirm.h"
#include "display.h"
#include "wheel.h"
#include <windows.h>
#include <string.h>

static const char kOrigProp[] = "aoxhook.wndproc";
static LRESULT CALLBACK GameWndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    WNDPROC orig = (WNDPROC)GetPropA(h, kOrigProp);
    if (m == WM_CLOSE || (m == WM_SYSKEYDOWN && w == VK_F4 && (l & (1 << 29)))) {   // see closeTick
        if (m == WM_CLOSE || !(l & (1 << 30))) requestClose();                      // not on auto-repeat
        return 0;
    }
    if (m == WM_ACTIVATE) displayFocus(LOWORD(w) != WA_INACTIVE);
    if (m >= WM_MOUSEMOVE && m <= WM_MBUTTONDBLCLK) l = mouseToGame(h, l);
    if (m == WM_MOUSEWHEEL && onMouseWheel(w)) return 0;
    return orig ? CallWindowProcA(orig, h, m, w, l) : DefWindowProcA(h, m, w, l);
}
static BOOL CALLBACK SubclassGameWnd(HWND h, LPARAM) {
    DWORD pid; GetWindowThreadProcessId(h, &pid);
    if (pid != GetCurrentProcessId() || GetPropA(h, kOrigProp)) return TRUE;
    char cls[32]; if (!GetClassNameA(h, cls, sizeof cls) || strcmp(cls, "eXigo Gui") != 0) return TRUE;   // the game window only
    WNDPROC old = (WNDPROC)GetWindowLongPtrA(h, GWLP_WNDPROC);
    if (!old || old == GameWndProc) return TRUE;
    SetPropA(h, kOrigProp, (HANDLE)old);
    SetWindowLongPtrA(h, GWLP_WNDPROC, (LONG_PTR)GameWndProc);
    return TRUE;
}
static DWORD WINAPI WindowWatcher(LPVOID) { for (;;) { EnumWindows(SubclassGameWnd, 0); Sleep(500); } }
void startWindowHook() { CloseHandle(CreateThread(NULL, 0, WindowWatcher, NULL, 0, NULL)); }
