#include "monitor.h"
#include "cvars.h"
#include "early_setting.h"
#include <stdio.h>

// ---- choice of the monitor ----
// gfx_Monitor = the number of the D3D adapter (one per monitor, 0 = primary), the item of the combo in Options.
// The game creates its device in a window before it reads Config.con, later it only calls Reset, and the adapter of a device
// cannot be changed. So the value is also kept in the registry for the next start. A borderless window needs no certain
// adapter and moves at once (displayTick); exclusive full screen stays on the monitor of the device until a restart.
static EarlySetting gSaved = { "Monitor", -1 };
static IDirect3D9* gD3D; static UINT gDevice;          // adapter of the device

static int wanted() { return cvarsReady() ? (int)(cvarValue(&gMonitor) + 0.5f) : gSaved.get(); }
int monitorIndex(int w, int count) { return w > 0 && w < count ? w : 0; }
int monitorChosen() { return gD3D ? monitorIndex(wanted(), (int)gD3D->GetAdapterCount()) : 0; }
UINT monitorForDevice(IDirect3D9* d) { gD3D = d; return gDevice = monitorChosen(); }
UINT monitorPrimary() { return gDevice = 0; }
UINT monitorForModes(bool borderless) { return borderless ? monitorChosen() : gDevice; }

bool monitorRect(HWND h, bool borderless, RECT* r) {
    MONITORINFO mi; mi.cbSize = sizeof mi;
    HMONITOR m = gD3D ? gD3D->GetAdapterMonitor(monitorForModes(borderless)) : 0;
    if (!m || !GetMonitorInfoA(m, &mi)) {              // e.g. just unplugged
        mi.cbSize = sizeof mi;
        if (!GetMonitorInfoA(MonitorFromWindow(h, MONITOR_DEFAULTTOPRIMARY), &mi)) return false;
    }
    *r = mi.rcMonitor;
    return true;
}
int monitorList(char* out, int cap) {
    int count = gD3D ? (int)gD3D->GetAdapterCount() : 1, all = wanted() + 1, n = 0;
    if (all < count) all = count;
    if (all > 9) all = 9;
    *out = 0;
    for (int i = 0; i < all; i++) {                    // a monitor that is off now keeps its item, or the combo would be empty
        char b[48]; int k = sprintf(b, "%s%d", i ? "&#10;" : "", i + 1);
        MONITORINFOEXA mi; mi.cbSize = sizeof mi; DEVMODEA dm; memset(&dm, 0, sizeof dm); dm.dmSize = sizeof dm;
        HMONITOR m = gD3D && i < count ? gD3D->GetAdapterMonitor(i) : 0;
        if (m && GetMonitorInfoA(m, &mi) && EnumDisplaySettingsA(mi.szDevice, ENUM_CURRENT_SETTINGS, &dm))
            k += sprintf(b + k, ": %ux%u", dm.dmPelsWidth, dm.dmPelsHeight);
        if (n + k >= cap) break;
        memcpy(out + n, b, k + 1); n += k;
    }
    return n;
}
void monitorTick() { if (cvarsReady() && wanted() >= 0) gSaved.set(wanted()); }
