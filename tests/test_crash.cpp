// writeCrashDump: a dump with the exception, the right thread and the comment, also after a stack overflow.
#include "../src/crash_dump.h"
#include <dbghelp.h>
#include <stdio.h>
#include <string.h>
#pragma comment(lib, "dbghelp.lib")

static wchar_t gDir[MAX_PATH], gPath[MAX_PATH];
static bool gOk;
static int filter(EXCEPTION_POINTERS* ep) { gOk = writeCrashDump(gDir, ep, "note", gPath); return EXCEPTION_EXECUTE_HANDLER; }
static bool check(DWORD code) {
    if (!gOk) return false;
    HANDLE f = CreateFileW(gPath, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL), m = CreateFileMappingW(f, NULL, PAGE_READONLY, 0, 0, NULL);
    void* v = MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0); PMINIDUMP_DIRECTORY d; void* s; ULONG n; bool ok = false;
    if (v && MiniDumpReadDumpStream(v, ExceptionStream, &d, &s, &n)) {
        MINIDUMP_EXCEPTION_STREAM* e = (MINIDUMP_EXCEPTION_STREAM*)s;
        ok = e->ThreadId == GetCurrentThreadId() && e->ExceptionRecord.ExceptionCode == code
             && MiniDumpReadDumpStream(v, CommentStreamA, &d, &s, &n) && strcmp((char*)s, "note") == 0;
    }
    if (v) UnmapViewOfFile(v); CloseHandle(m); CloseHandle(f); DeleteFileW(gPath);
    gOk = false;
    return ok;
}
#pragma warning(disable: 4717)
static int deep(volatile int* p) { volatile char a[4096]; a[0] = (char)*p; return deep((volatile int*)a) + a[1]; }

int main() {
    GetModuleFileNameW(NULL, gDir, MAX_PATH); wcscpy(wcsrchr(gDir, L'\\') + 1, L"crash_test\\Crash");      // both levels are missing
    __try { *(volatile int*)0 = 1; } __except (filter(GetExceptionInformation())) {}
    bool av = check(EXCEPTION_ACCESS_VIOLATION);
    volatile int x = 0;
    __try { deep(&x); } __except (filter(GetExceptionInformation())) {}
    bool so = check(EXCEPTION_STACK_OVERFLOW);
    bool plain = writeCrashDump(gDir, 0, "note", gPath); if (plain) DeleteFileW(gPath);                      // no exception record
    RemoveDirectoryW(gDir); *wcsrchr(gDir, L'\\') = 0; RemoveDirectoryW(gDir);
    printf("test_crash: access violation %s, stack overflow %s, no exception %s\n", av ? "OK" : "FAILED", so ? "OK" : "FAILED", plain ? "OK" : "FAILED");
    return av && so && plain ? 0 : 1;
}
