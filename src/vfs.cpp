#include "vfs.h"
#include "hook.h"
#include "layout_template.h"
#include "resolution.h"
#include <windows.h>
#include <stdlib.h>
#include <string.h>

typedef void* (__fastcall *PFNOPEN)(void* self, void* edx, const char* path);
static PFNOPEN gOrigOpen;
static int endsWithI(const char* s, const char* suf) { size_t a = strlen(s), b = strlen(suf); return a >= b && _stricmp(s + a - b, suf) == 0; }
// current GUI width: the VFS keeps "gui\<width>\" at +0xc of the object at 0xecb9ac (set before every mode change)
int curWidth() {
    const char* s = *(const char**)(at(0xecb9ac) + 0xc);
    if (!s || IsBadReadPtr(s, 8) || _strnicmp(s, "gui\\", 4) != 0) return 0;
    return atoi(s + 4);
}

#define MAXOV 1024
struct Ov { char* buf; unsigned cap; char* orig; char path[96]; };
static Ov gOv[MAXOV]; static int gOvN;
static Ov* findOv(char* buf) { for (int i = 0; i < gOvN; i++) if (gOv[i].buf == buf) return &gOv[i]; return 0; }
static void* __fastcall HookOpen(void* self, void* edx, const char* path) {
    void* r = gOrigOpen(self, edx, path);
    unsigned* o = (unsigned*)r;
    // only text files are ever patched; everything else (textures, models, sounds) returns at once
    if (!o || !path || !(endsWithI(path, ".xml") || endsWithI(path, ".txt") || endsWithI(path, ".trig"))) return r;
    if (IsBadWritePtr(o, 12)) return r;
    char* dst = (char*)o[1]; unsigned cap = o[2];
    if (!dst || !cap) return r;
    // a buffer we patched earlier for the same file: put the original text back first (resolution may have changed)
    Ov* ov = findOv(dst);
    if (ov && (ov->cap != cap || _stricmp(ov->path, path) != 0)) { free(ov->orig); *ov = gOv[--gOvN]; ov = 0; }
    int W = curWidth(), H = W ? ResHeight(W) : 0;
    Tpl* t = (W >= 1280 && H >= 1024) ? getTemplate(path) : 0;
    if (t && W == 1280 && !t->all) t = 0;
    if (!ov && !t) return r;
    if (IsBadWritePtr(dst, cap)) return r;
    if (ov) memcpy(dst, ov->orig, cap);
    if (!t) return r;
    static char* tmp; static unsigned tmpCap;
    if (tmpCap < cap) { free(tmp); tmp = (char*)malloc(cap); tmpCap = tmp ? cap : 0; if (!tmp) return r; }
    int n = evalTemplate(t, tmp, cap, W, H);
    if (n < 0) return r;                                          // does not fit: keep the original file
    if (!ov && gOvN < MAXOV && strlen(path) < sizeof gOv[0].path) {
        ov = &gOv[gOvN++]; ov->buf = dst; ov->cap = cap; strcpy(ov->path, path);
        ov->orig = (char*)malloc(cap); memcpy(ov->orig, dst, cap);
    }
    memcpy(dst, tmp, n); memset(dst + n, ' ', cap - n);
    return r;
}
void installVfsHook() {
    static int done; if (done) return;
    void** obj = (void**)at(0xecb9ac);
    if (IsBadReadPtr(obj, 4) || !*obj) return;
    void** vt = (void**)*obj;
    DWORD old; VirtualProtect(&vt[2], 4, PAGE_EXECUTE_READWRITE, &old);
    gOrigOpen = (PFNOPEN)vt[2]; vt[2] = (void*)HookOpen;
    VirtualProtect(&vt[2], 4, old, &old);
    done = 1;
}
static DWORD WINAPI Poller(LPVOID) { for (int i = 0; i < 60000; i++) { void** obj = (void**)at(0xecb9ac); if (*obj) { installVfsHook(); return 0; } Sleep(1); } return 0; }
void startVfsPoller() { CloseHandle(CreateThread(NULL, 0, Poller, NULL, 0, NULL)); }
