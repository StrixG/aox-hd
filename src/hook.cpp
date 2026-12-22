#include "hook.h"
#include <stdio.h>
#include <string.h>

enum { TRAMPOLINE = 32, JMP = 5 };

static int hexBytes(char* out, const unsigned char* p, int n) {
    int k = 0;
    for (int i = 0; i < n && i < 32; i++) k += sprintf(out + k, " %02x", p[i]);
    return k;
}
// one line per skipped patch; the first one in a run starts the file anew
static void logSkipped(const char* what, unsigned va, const char* why, const void* expect, int n) {
    static bool started;
    char line[512]; SYSTEMTIME t; GetLocalTime(&t);
    int k = sprintf(line, "%04d-%02d-%02d %02d:%02d:%02d %s 0x%06x skipped: %s", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, what, va, why);
    if (expect) {
        k += sprintf(line + k, ", expected"); k += hexBytes(line + k, (const unsigned char*)expect, n);
        k += sprintf(line + k, ", found"); k += hexBytes(line + k, (const unsigned char*)va, n);
    } else k += sprintf(line + k, " (n = %d)", n);
    k += sprintf(line + k, "\r\n");
    OutputDebugStringA(line);
    char path[MAX_PATH + 16]; DWORD len = GetModuleFileNameA(NULL, path, MAX_PATH);
    if (!len || len >= MAX_PATH) return;
    char* s = strrchr(path, '\\'); strcpy(s ? s + 1 : path, "aoxhook.log");
    HANDLE f = CreateFileA(path, FILE_APPEND_DATA, FILE_SHARE_READ, NULL, started ? OPEN_ALWAYS : CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return;
    DWORD done; WriteFile(f, line, k, &done, NULL); CloseHandle(f);
    started = true;
}

bool patchBytes(unsigned va, const void* expect, const void* repl, int n) {
    unsigned char* at = (unsigned char*)va;
    if (expect && memcmp(at, expect, n) != 0) { logSkipped("patch", va, "unexpected bytes", expect, n); return false; }
    DWORD old; VirtualProtect(at, n, PAGE_EXECUTE_READWRITE, &old);
    memcpy(at, repl, n);
    VirtualProtect(at, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, n);
    return true;
}
static bool patchBranch(unsigned char op, unsigned va, const unsigned char* expect, int n, void* fn) {
    unsigned char rep[32];
    if (n < JMP || n > (int)sizeof rep) { logSkipped("patch", va, "bad size", 0, n); return false; }
    memset(rep, 0x90, sizeof rep);
    rep[0] = op; *(int*)(rep + 1) = (int)((unsigned)fn - (va + 5));
    return patchBytes(va, expect, rep, n);
}
bool patchCall(unsigned va, const unsigned char* expect, int n, void* fn) { return patchBranch(0xe8, va, expect, n, fn); }
bool patchJump(unsigned va, const unsigned char* expect, int n, void* fn) { return patchBranch(0xe9, va, expect, n, fn); }
void* hookFn(unsigned va, const unsigned char* expect, int n, void* hook) {
    unsigned char* at = (unsigned char*)va;
    if (n < JMP || n + JMP > TRAMPOLINE) { logSkipped("hook", va, "bad size", 0, n); return 0; }
    if (memcmp(at, expect, n) != 0) { logSkipped("hook", va, "unexpected bytes", expect, n); return 0; }
    unsigned char* t = (unsigned char*)VirtualAlloc(NULL, TRAMPOLINE, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!t) { logSkipped("hook", va, "no memory for the trampoline", 0, n); return 0; }
    memcpy(t, at, n); t[n] = 0xe9; *(int*)(t + n + 1) = (int)((at + n) - (t + n + 5));
    patchJump(va, 0, JMP, hook);
    return t;
}
void hookSlot(void* obj, int idx, void* fn, void** orig) {
    void** slot = &(*(void***)obj)[idx];
    if (*slot == fn) return;
    if (!*orig) *orig = *slot;
    patchBytes((unsigned)slot, 0, &fn, 4);
}
