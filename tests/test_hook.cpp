// hookFn / patchBytes on a function built in memory: hooking, skipping on unexpected bytes and bad sizes, the log.
#include "../src/hook.h"
#include <stdio.h>
#include <string.h>

#define CHECK(c) do { if (!(c)) { printf("test_hook: line %d failed: %s\n", __LINE__, #c); return 1; } } while (0)
typedef int (__cdecl *FN)();
static FN orig;
static int __cdecl Hook() { return orig() + 1; }

int main() {
    char path[MAX_PATH], log[2048]; GetModuleFileNameA(NULL, path, MAX_PATH); strcpy(strrchr(path, '\\') + 1, "aoxhook.log");
    DeleteFileA(path);
    unsigned char* f = (unsigned char*)VirtualAlloc(NULL, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    unsigned char code[64]; memset(code, 0x90, sizeof code);
    code[0] = 0xb8; *(int*)(code + 1) = 41; code[40] = 0xc3;                    // mov eax,41; nops; ret
    unsigned va = (unsigned)f;

    memcpy(f, code, 64);
    orig = (FN)hookFn(va, code, 27, (void*)Hook);                              // the largest size that fits
    CHECK(orig && ((FN)f)() == 42);
    CHECK(GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES);                // no failures = no log

    memcpy(f, code, 64);
    CHECK(!hookFn(va, code, 28, (void*)Hook) && !hookFn(va, code, 4, (void*)Hook));
    unsigned char wrong[5] = { 0xb8, 42, 0, 0, 0 };
    CHECK(!hookFn(va, wrong, 5, (void*)Hook) && !patchBytes(va, wrong, code, 5));
    CHECK(memcmp(f, code, 64) == 0);                                           // skipped = untouched

    FILE* l = fopen(path, "rb"); CHECK(l);
    log[fread(log, 1, sizeof log - 1, l)] = 0; fclose(l);
    int lines = 0; for (char* p = log; (p = strchr(p, '\n')) != 0; p++) lines++;
    CHECK(lines == 4 && strstr(log, "bad size (n = 28)") && strstr(log, "expected b8 2a 00 00 00, found b8 29 00 00 00"));
    DeleteFileA(path);
    printf("test_hook: OK, sample log line:\n%s", strstr(log, "(n = 4)") + 9);
    return 0;
}
