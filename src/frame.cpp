#include "frame.h"
#include "close_confirm.h"
#include "crash_dump.h"
#include "display.h"
#include "hook.h"
#include "interp.h"
#include "language.h"
#include "texture_dump.h"

typedef void (__cdecl *PFNVOID0)();
static PFNVOID0 oFrame;
static void __cdecl HFrame() {           // 0x6da8b0 render + Present
    interpFrameBegin();
    oFrame();
    interpFrameEnd();
    closeTick();
    displayTick();
    crashDumpsTick();
    languageTick();
    textureDumpTick();
}
void installFrameHook() {
    unsigned char pFrm[6] = { 0x8b, 0x0d }; *(unsigned*)(pFrm + 2) = at(0xf9a494);                          // mov ecx,[0f9a494h]
    oFrame = (PFNVOID0)hookFn(at(0x6da8b0), pFrm, sizeof pFrm, (void*)HFrame);
}
