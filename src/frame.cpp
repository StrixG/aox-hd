#include "frame.h"
#include "close_confirm.h"
#include "crash_dump.h"
#include "display.h"
#include "hook.h"
#include "interp.h"

typedef void (__cdecl *PFNVOID0)();
static PFNVOID0 oFrame;
static void __cdecl HFrame() {           // 0x6da8b0 render + Present
    interpFrameBegin();
    oFrame();
    interpFrameEnd();
    closeTick();
    displayTick();
    crashDumpsTick();
}
void installFrameHook() {
    static const unsigned char pFrm[] = { 0x8b, 0x0d, 0x94, 0xa4, 0xf9, 0x00 };                        // mov ecx,[0f9a494h]
    oFrame = (PFNVOID0)hookFn(0x6da8b0, pFrm, sizeof pFrm, (void*)HFrame);
}
