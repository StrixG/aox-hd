#include "hook.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

enum { TRAMPOLINE = 32, JMP = 5 };

// ---- addresses of the running build ----
struct Pair { unsigned ru, here; };                      // sorted by ru
static const Pair kEn14[] = {
#include "addresses_en14.inc"
};
static bool isEnglish() {
    static int en = -1;
    if (en < 0) {
        const char* b = (const char*)GetModuleHandleA(NULL);
        const IMAGE_NT_HEADERS* h = (const IMAGE_NT_HEADERS*)(b + ((const IMAGE_DOS_HEADER*)b)->e_lfanew);
        en = h->FileHeader.TimeDateStamp == EN14_STAMP && h->OptionalHeader.AddressOfEntryPoint == EN14_ENTRY;
    }
    return en != 0;
}
const char* gameId() { return isEnglish() ? "en14" : "ru14"; }
unsigned at(unsigned va) {
    if (!isEnglish()) return va;
    int lo = 0, hi = sizeof kEn14 / sizeof *kEn14 - 1;
    while (lo <= hi) {
        int m = (lo + hi) / 2;
        if (kEn14[m].ru == va) return kEn14[m].here;
        if (kEn14[m].ru < va) lo = m + 1; else hi = m - 1;
    }
    logLine("no address for 0x%06x in %s", va, gameId());        // aox.py test checks that this cannot happen
    return 0;
}

static int hexBytes(char* out, const unsigned char* p, int n) {
    int k = 0;
    for (int i = 0; i < n && i < 32; i++) k += sprintf(out + k, " %02x", p[i]);
    return k;
}
// the first line in a run starts the file anew
static void appendLog(const char* line, int k) {
    static bool started;
    OutputDebugStringA(line);
    char path[MAX_PATH + 16]; DWORD len = GetModuleFileNameA(NULL, path, MAX_PATH);
    if (!len || len >= MAX_PATH) return;
    char* s = strrchr(path, '\\'); strcpy(s ? s + 1 : path, "aoxhook.log");
    HANDLE f = CreateFileA(path, FILE_APPEND_DATA, FILE_SHARE_READ, NULL, started ? OPEN_ALWAYS : CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return;
    DWORD done; WriteFile(f, line, k, &done, NULL); CloseHandle(f);
    started = true;
}
static int timeStamp(char* line) {
    SYSTEMTIME t; GetLocalTime(&t);
    return sprintf(line, "%04d-%02d-%02d %02d:%02d:%02d ", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
}
void logLine(const char* fmt, ...) {
    char line[512]; int k = timeStamp(line);
    va_list a; va_start(a, fmt); int n = _vsnprintf(line + k, sizeof line - k - 3, fmt, a); va_end(a);
    k = n < 0 ? (int)sizeof line - 3 : k + n;
    strcpy(line + k, "\r\n"); appendLog(line, k + 2);
}
// one line per skipped patch
static void logSkipped(const char* what, unsigned va, const char* why, const void* expect, int n) {
    char line[512]; int k = timeStamp(line);
    k += sprintf(line + k, "%s 0x%06x skipped: %s", what, va, why);
    if (expect) {
        k += sprintf(line + k, ", expected"); k += hexBytes(line + k, (const unsigned char*)expect, n);
        k += sprintf(line + k, ", found"); k += hexBytes(line + k, (const unsigned char*)va, n);
    } else k += sprintf(line + k, " (n = %d)", n);
    k += sprintf(line + k, "\r\n");
    appendLog(line, k);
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
bool redirectCall(unsigned va, unsigned target, void* fn) {
    unsigned char orig[5] = { 0xe8 }; *(int*)(orig + 1) = (int)(target - (va + 5));
    return patchCall(va, orig, 5, fn);
}
bool redirectImport(unsigned va, unsigned iat, void* fn) {
    unsigned char orig[6] = { 0xff, 0x15 }; *(unsigned*)(orig + 2) = iat;
    return patchCall(va, orig, 6, fn);
}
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
