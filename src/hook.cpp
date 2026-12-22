#include "hook.h"
#include <string.h>

bool patchBytes(unsigned va, const void* expect, const void* repl, int n) {
    unsigned char* at = (unsigned char*)va;
    if (expect && memcmp(at, expect, n) != 0) return false;
    DWORD old; VirtualProtect(at, n, PAGE_EXECUTE_READWRITE, &old);
    memcpy(at, repl, n);
    VirtualProtect(at, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, n);
    return true;
}
static bool patchBranch(unsigned char op, unsigned va, const unsigned char* expect, int n, void* fn) {
    unsigned char rep[32];
    if (n < 5 || n > (int)sizeof rep) return false;
    memset(rep, 0x90, sizeof rep);
    rep[0] = op; *(int*)(rep + 1) = (int)((unsigned)fn - (va + 5));
    return patchBytes(va, expect, rep, n);
}
bool patchCall(unsigned va, const unsigned char* expect, int n, void* fn) { return patchBranch(0xe8, va, expect, n, fn); }
bool patchJump(unsigned va, const unsigned char* expect, int n, void* fn) { return patchBranch(0xe9, va, expect, n, fn); }
void* hookFn(unsigned va, const unsigned char* expect, int n, void* hook) {
    unsigned char* at = (unsigned char*)va;
    if (memcmp(at, expect, n) != 0) return 0;
    unsigned char* t = (unsigned char*)VirtualAlloc(NULL, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!t) return 0;
    memcpy(t, at, n); t[n] = 0xe9; *(int*)(t + n + 1) = (int)((at + n) - (t + n + 5));
    patchJump(va, 0, 5, hook);
    return t;
}
void hookSlot(void* obj, int idx, void* fn, void** orig) {
    void** slot = &(*(void***)obj)[idx];
    if (*slot == fn) return;
    if (!*orig) *orig = *slot;
    patchBytes((unsigned)slot, 0, &fn, 4);
}
