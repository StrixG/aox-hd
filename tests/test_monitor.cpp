// Choice of the monitor with a made-up Direct3D of two adapters: before the cvars are known, after, and with a monitor gone.
#include "../src/monitor.h"
#include "../src/cvars.h"
#include <stdio.h>
#include <string.h>

static bool gReady; static float gValue;                                                   // in place of cvars.cpp
CvarHandle gMonitor;
bool cvarsReady() { return gReady; }
float cvarValue(CvarHandle*) { return gValue; }

static UINT gCount = 2; static HMONITOR gReal;
static UINT STDMETHODCALLTYPE Count(IDirect3D9*) { return gCount; }
static HMONITOR STDMETHODCALLTYPE Monitor(IDirect3D9*, UINT i) { return i == 1 ? gReal : 0; }     // the real one plays the second
static int bad;
static void check(bool ok, const char* what) { if (!ok) { bad++; printf("test_monitor: %s FAILED\n", what); } }

int main() {
    // the registry of the test, not of the user
    static const char kTest[] = "Software\\aox_test_monitor"; HKEY key;
    RegDeleteTreeA(HKEY_CURRENT_USER, kTest);
    if (RegCreateKeyExA(HKEY_CURRENT_USER, kTest, 0, 0, 0, KEY_ALL_ACCESS, 0, &key, 0) || RegOverridePredefKey(HKEY_CURRENT_USER, key)) { printf("test_monitor: no registry\n"); return 1; }
    DWORD v = 1; RegSetKeyValueA(HKEY_CURRENT_USER, "Software\\Armies of Exigo HD", "Monitor", REG_DWORD, &v, sizeof v);

    POINT o = { 0, 0 }; gReal = MonitorFromPoint(o, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi; mi.cbSize = sizeof mi; GetMonitorInfoA(gReal, &mi);
    void* vt[17] = {}; vt[4] = (void*)Count; vt[15] = (void*)Monitor; void* fake = vt; IDirect3D9* d = (IDirect3D9*)&fake;

    check(monitorIndex(0, 2) == 0 && monitorIndex(1, 2) == 1 && monitorIndex(2, 2) == 0 && monitorIndex(-1, 2) == 0, "index");
    check(monitorForDevice(d) == 1, "saved choice at the start");
    RECT r; check(monitorRect(0, false, &r) && EqualRect(&r, &mi.rcMonitor), "rectangle");
    char list[128]; int n = monitorList(list, sizeof list);
    check(n == (int)strlen(list) && !strncmp(list, "1&#10;2: ", 9), "list");
    char tiny[12]; n = monitorList(tiny, sizeof tiny); check(n == 1 && !strcmp(tiny, "1"), "list that does not fit");

    gReady = true; gValue = 0; monitorTick();                                              // chosen in Options: the first one
    check(monitorForModes(true) == 0 && monitorForModes(false) == 1, "window moves at once, full screen stays");
    v = 9; DWORD size = sizeof v; RegGetValueA(HKEY_CURRENT_USER, "Software\\Armies of Exigo HD", "Monitor", RRF_RT_REG_DWORD, 0, &v, &size);
    check(v == 0, "saved for the next start");
    gValue = 1; gCount = 1; check(monitorForDevice(d) == 0, "monitor gone");
    monitorList(list, sizeof list); check(!strcmp(list, "1&#10;2"), "its item stays");

    RegOverridePredefKey(HKEY_CURRENT_USER, 0); RegCloseKey(key); RegDeleteTreeA(HKEY_CURRENT_USER, kTest);
    if (!bad) printf("test_monitor: OK\n");
    return bad != 0;
}
