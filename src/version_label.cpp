#include "version_label.h"
#include "hook.h"
#include "version.h"
#include "vfs.h"
#include <string.h>

// ---- game version in the corner of the menus: "1.4.<mod version> HD" ----
// 0x52b4f0(menu, left) creates the label "AppVersionLbl2" inside the menu window with the text formatted by 0x7e4870.
// Above 1280 the menu is a centred 1280x1024 box that clips its children, so the label cannot reach the screen corner:
// it stays empty there and the desktop layouts draw the text instead (VERSION in tools\make_layouts.py, same text).
// The version object 0xf5857c itself is left alone: saves, replays and network games compare it.
static char* __fastcall VersionText(void*, void*, char* buf, int) {     // buf: 24 bytes on the caller's stack
    static_assert(sizeof VERSION_LABEL <= 24, "version label too long");
    strcpy(buf, curWidth() > 1280 ? "" : VERSION_LABEL);
    return buf;
}
void installVersionLabel() {
    redirectCall(at(0x52b5c9), at(0x7e4870), (void*)VersionText);
}
