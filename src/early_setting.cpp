#include "early_setting.h"
#include <windows.h>

static const char kKey[] = "Software\\Armies of Exigo HD";

int EarlySetting::get() {
    if (value < 0) {
        DWORD v = 0, n = sizeof v;
        value = RegGetValueA(HKEY_CURRENT_USER, kKey, name, RRF_RT_REG_DWORD, 0, &v, &n) == ERROR_SUCCESS && v < 0x10000 ? (int)v : 0;
    }
    return value;
}
void EarlySetting::set(int v) {
    if (v == get()) return;
    DWORD d = value = v;
    RegSetKeyValueA(HKEY_CURRENT_USER, kKey, name, REG_DWORD, &d, sizeof d);
}
