#include "options_window.h"
#include "game.h"
#include "hook.h"
#include "resolution.h"
#include "vfs.h"

// ---- Options window opens centred on its parent / the GUI desktop (layouts keep the 1024x768 position 107,74) ----
// OptionsWindow vtable 0x9bab98, slot 17 = Show(bool). Rect at +0x94 {l,t,r,b} relative to the parent (+0x14);
// 0x6ddee0(obj, propIndex, value...) = SetProperty, [obj+0xec] = index of ObjectRect. Root desktop widget = [*(0xf9a494)+0x66a8].
typedef void (__fastcall *PFNSHOWW)(void* self, void* edx, int show);
static PFNSHOWW oOptShow;
static void centerOnParent(unsigned char* o) {
    unsigned char* par = *(unsigned char**)(o + 0x14);
    if (!par) {                                                   // not attached yet: it goes on the root desktop widget
        unsigned char* desk = guiManager();
        if (desk && !IsBadReadPtr(desk + 0x66a8, 4)) par = *(unsigned char**)(desk + 0x66a8);
    }
    int pw, ph;
    if (par && !IsBadReadPtr(par + 0x94, 16)) { int* pr = (int*)(par + 0x94); pw = pr[2] - pr[0]; ph = pr[3] - pr[1]; }
    else { pw = curWidth(); ph = ResHeight(pw); }
    int* r = (int*)(o + 0x94);
    int w = r[2] - r[0], h = r[3] - r[1];
    if (w <= 0 || h <= 0 || pw < w || ph < h) return;
    int nr[4] = { (pw - w) / 2, (ph - h) / 2, 0, 0 }; nr[2] = nr[0] + w; nr[3] = nr[1] + h;
    if (nr[0] == r[0] && nr[1] == r[1]) return;
    int idx = *(int*)(o + 0xec);
    unsigned setProp = at(0x6ddee0);
    __asm { sub esp, 16
            mov eax, esp
            mov ecx, nr[0]
            mov [eax], ecx
            mov ecx, nr[4]
            mov [eax + 4], ecx
            mov ecx, nr[8]
            mov [eax + 8], ecx
            mov ecx, nr[12]
            mov [eax + 12], ecx
            push idx
            push o
            call setProp
            add esp, 0x18 }
}
static void __fastcall HOptShow(void* self, void* edx, int show) {
    if (show & 0xff) centerOnParent((unsigned char*)self);
    oOptShow(self, edx, show);
}
void installOptionsCentering() {
    void** slot = (void**)(at(0x9bab98) + 17 * 4);
    if (*slot != (void*)at(0x491f10)) return;
    oOptShow = (PFNSHOWW)*slot; void* nv = (void*)HOptShow;
    patchBytes((unsigned)slot, 0, &nv, 4);
}
