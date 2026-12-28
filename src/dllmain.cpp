// aoxhook.dll - Armies of Exigo HD. Loaded in place of libxml2.dll, patches the game in memory before it starts.
// Each feature is a module with an install function; all patches check the original bytes first.
#include <windows.h>
#include "camera_sway.h"
#include "crash_dump.h"
#include "cvars.h"
#include "display.h"
#include "font_hires.h"
#include "frame.h"
#include "frame_rate.h"
#include "game_clock.h"
#include "interp.h"
#include "language.h"
#include "libxml_proxy.h"
#include "msaa.h"
#include "options_window.h"
#include "render_fixes.h"
#include "resolution.h"
#include "texture_pack.h"
#include "version_label.h"
#include "vfs.h"
#include "window.h"

BOOL WINAPI DllMain(HINSTANCE, DWORD reason, LPVOID) {
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    initLibxml();
    installCrashDumps();
    installGameClock();
    installResolution();
    installDisplay();
    installHiresFonts();
    installCvars();
    installLanguage();
    installInterpolation();
    installFrameHook();
    installFrameRateFixes();
    installCameraSway();
    installRenderFixes();
    installOptionsCentering();
    installVersionLabel();
    installTexturePack();
    installMsaa();
    startVfsPoller();
    startWindowHook();
    return TRUE;
}
