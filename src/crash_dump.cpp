#include "crash_dump.h"
#include "hook.h"
#include "version.h"
#include <dbghelp.h>
#include <shlobj.h>
#include <stdio.h>

// ---- crash dumps ----
// The game turns hardware exceptions of the main thread into C++ ones (_set_se_translator, 0x7eaf70). Three ways to a dump:
// - Veh: the throw of such a translated exception (object: vtable 0x9b2628, +4 = code, +8 = EXCEPTION_POINTERS*). On
//   current Windows the search for its handler can break off, and then the process ends without calling any filter.
//   Some of these errors are survived (AI code): if the thread gets to draw another frame, the dump is deleted.
// - HFatal: 0x7e5a70, the "fatal exception" method that WinMain calls before _exit(-1), for the engine's own exceptions.
// - Filter: the ordinary unhandled exception filter, for the other threads.
// dbghelp.dll is taken from the system: the game folder has a version of 2002, already loaded under the same name.

typedef BOOL (WINAPI *PFNWRITEDUMP)(HANDLE, DWORD, HANDLE, MINIDUMP_TYPE, PMINIDUMP_EXCEPTION_INFORMATION,
                                    PMINIDUMP_USER_STREAM_INFORMATION, PMINIDUMP_CALLBACK_INFORMATION);
static const int kMaxDumps = 2;                               // per run: a second one can come from the shutdown code
static const int kMaxTries = 8;                               // dumps of errors that may be survived
static wchar_t gDir[MAX_PATH];
static LPTOP_LEVEL_EXCEPTION_FILTER gPrevFilter;

static PFNWRITEDUMP writeDumpFn() {
    static PFNWRITEDUMP fn;
    if (fn) return fn;
    wchar_t path[MAX_PATH + 16]; UINT n = GetSystemDirectoryW(path, MAX_PATH);
    if (!n || n >= MAX_PATH) return 0;
    lstrcatW(path, L"\\dbghelp.dll");
    HMODULE m = LoadLibraryW(path);
    return fn = m ? (PFNWRITEDUMP)GetProcAddress(m, "MiniDumpWriteDump") : 0;
}

struct Job { const wchar_t* dir; EXCEPTION_POINTERS* ep; const char* note; DWORD tid; wchar_t path[MAX_PATH]; bool ok; };
static DWORD WINAPI DumpThread(LPVOID p) {
    Job* j = (Job*)p;
    PFNWRITEDUMP fn = writeDumpFn();
    if (!fn || lstrlenW(j->dir) > MAX_PATH - 48) return 0;
    wchar_t parent[MAX_PATH]; lstrcpyW(parent, j->dir);
    if (wchar_t* s = wcsrchr(parent, L'\\')) { *s = 0; CreateDirectoryW(parent, NULL); }
    CreateDirectoryW(j->dir, NULL);
    SYSTEMTIME t; GetLocalTime(&t);
    HANDLE f = INVALID_HANDLE_VALUE;
    for (int i = 0; i < 10 && f == INVALID_HANDLE_VALUE; i++) {   // the suffix: several dumps in one second
        int k = swprintf(j->path, MAX_PATH, L"%s\\AoXHD_%04d-%02d-%02d_%02d-%02d-%02d", j->dir, t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
        if (i) k += swprintf(j->path + k, MAX_PATH - k, L"_%d", i + 1);
        lstrcpyW(j->path + k, L".dmp");
        f = CreateFileW(j->path, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
        if (f == INVALID_HANDLE_VALUE && GetLastError() != ERROR_FILE_EXISTS) return 0;
    }
    if (f == INVALID_HANDLE_VALUE) return 0;
    MINIDUMP_EXCEPTION_INFORMATION ei = { j->tid, j->ep, FALSE };
    MINIDUMP_USER_STREAM us = { CommentStreamA, (ULONG)strlen(j->note) + 1, (void*)j->note };
    MINIDUMP_USER_STREAM_INFORMATION ui = { 1, &us };
    MINIDUMP_TYPE type = (MINIDUMP_TYPE)(MiniDumpWithIndirectlyReferencedMemory | MiniDumpWithUnloadedModules | MiniDumpWithThreadInfo);
    j->ok = fn(GetCurrentProcess(), GetCurrentProcessId(), f, type, j->ep ? &ei : 0, &ui, 0) != 0;
    CloseHandle(f);
    if (!j->ok) DeleteFileW(j->path);
    return 0;
}
// The dump is written by another thread: after a stack overflow the crashed one has no room left, and dbghelp cannot
// walk its caller reliably. The job is static because the wait may give up while the thread is still running.
bool writeCrashDump(const wchar_t* dir, EXCEPTION_POINTERS* ep, const char* note, wchar_t out[MAX_PATH]) {
    static Job j; static volatile LONG busy;
    if (InterlockedExchange(&busy, 1)) return false;
    j.dir = dir; j.ep = ep; j.note = note; j.tid = GetCurrentThreadId(); j.path[0] = 0; j.ok = false;
    HANDLE th = CreateThread(NULL, 0, DumpThread, &j, 0, NULL);
    if (!th) { busy = 0; return false; }
    bool done = WaitForSingleObject(th, 20000) == WAIT_OBJECT_0;
    CloseHandle(th);
    if (!done) return false;                                  // e.g. crashed under the loader lock; stays busy
    bool ok = j.ok;
    if (ok && out) lstrcpyW(out, j.path);
    busy = 0;
    return ok;
}

static volatile LONG gCount;
static bool report(const char* where, unsigned code, EXCEPTION_POINTERS* ep, wchar_t* out) {
    if (!gDir[0]) return false;
    if (InterlockedIncrement(&gCount) > kMaxDumps) { InterlockedDecrement(&gCount); return false; }
    static char note[512];
    MEMORYSTATUSEX ms; ms.dwLength = sizeof ms; GlobalMemoryStatusEx(&ms);
    _snprintf(note, sizeof note - 1, "Armies of Exigo " VERSION_LABEL " (%s), aoxhook.dll built " __DATE__ " " __TIME__ "\n%s, code 0x%08x, address 0x%08x\n"
              "screen %dx%d, address space %u MB, free %u MB\n", gameId(), where, code, ep ? (unsigned)ep->ExceptionRecord->ExceptionAddress : 0,
              GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), (unsigned)(ms.ullTotalVirtual >> 20), (unsigned)(ms.ullAvailVirtual >> 20));
    if (writeCrashDump(gDir, ep, note, out)) return true;
    InterlockedDecrement(&gCount);
    return false;
}

static wchar_t gPending[MAX_PATH];                            // dump of an error the game may survive
static DWORD gPendingTid;
static bool keepPending() { bool had = gPending[0] != 0; gPending[0] = 0; return had; }
static LONG CALLBACK Veh(EXCEPTION_POINTERS* ep) {            // sees every exception first, also the harmless ones
    static int tries;                                         // each one costs a pause, so not without end
    EXCEPTION_RECORD* r = ep->ExceptionRecord;
    if (gPending[0] || tries >= kMaxTries) return EXCEPTION_CONTINUE_SEARCH;
    unsigned code; EXCEPTION_POINTERS* ctx = ep;
    if (r->ExceptionCode == EXCEPTION_STACK_OVERFLOW) code = r->ExceptionCode;     // no room left for the translator
    else {
        if (r->ExceptionCode != 0xe06d7363 || r->NumberParameters < 3) return EXCEPTION_CONTINUE_SEARCH;
        unsigned* e = (unsigned*)r->ExceptionInformation[1];                      // 0 = rethrow
        if (!e || e[0] != at(0x9b2628)) return EXCEPTION_CONTINUE_SEARCH;
        code = e[1];
        if (e[2]) ctx = (EXCEPTION_POINTERS*)e[2];             // the crash itself, its stack is not unwound yet
    }
    tries++;
    gPendingTid = GetCurrentThreadId();
    report("exception", code, ctx, gPending);
    return EXCEPTION_CONTINUE_SEARCH;
}
void crashDumpsTick() {
    if (!gPending[0] || gPendingTid != GetCurrentThreadId()) return;
    DeleteFileW(gPending); gPending[0] = 0;                   // survived
    InterlockedDecrement(&gCount);
}

typedef bool (__fastcall *PFNFATAL)(void* self, void* edx);
static PFNFATAL oFatal;
static bool __fastcall HFatal(void* self, void* edx) {
    unsigned* e = (unsigned*)self;
    if (!keepPending()) report("fatal exception", e[1], (EXCEPTION_POINTERS*)e[2], 0);
    return oFatal(self, edx);                                 // the game's own message box
}
static LONG WINAPI Filter(EXCEPTION_POINTERS* ep) {
    if (!keepPending()) report("unhandled exception", ep->ExceptionRecord->ExceptionCode, ep, 0);
    return gPrevFilter ? gPrevFilter(ep) : EXCEPTION_CONTINUE_SEARCH;
}
// Not in DllMain: loading libraries is not allowed there. dbghelp is loaded in advance, not in the middle of a crash.
static DWORD WINAPI Prepare(LPVOID) {
    wchar_t docs[MAX_PATH];
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_PERSONAL, NULL, 0, docs)) && lstrlenW(docs) < MAX_PATH - 80) {
        lstrcatW(docs, L"\\Armies of Exigo\\Crash");
        lstrcpyW(gDir, docs);
    }
    writeDumpFn();
    gPrevFilter = SetUnhandledExceptionFilter(Filter);
    AddVectoredExceptionHandler(1, Veh);
    return 0;
}
void installCrashDumps() {
    static const unsigned char orig[5] = { 0x55, 0x8b, 0xec, 0x6a, 0xff };                             // push ebp; mov ebp,esp; push -1
    oFatal = (PFNFATAL)hookFn(at(0x7e5a70), orig, sizeof orig, (void*)HFatal);
    CloseHandle(CreateThread(NULL, 0, Prepare, NULL, 0, NULL));
}
