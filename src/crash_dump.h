// Minidumps of crashes: <Documents>\Armies of Exigo\Crash\AoXHD_<date>_<time>.dmp
#pragma once
#include <windows.h>

void installCrashDumps();
void crashDumpsTick();                                       // once per frame: drops the dump of an error the game survived
// Writes a dump of the process into dir (created if missing; its parent must exist or be creatable too). ep = 0: no
// exception record, only the stacks. note is stored as the dump's comment. The path goes to out if it is not 0.
bool writeCrashDump(const wchar_t* dir, EXCEPTION_POINTERS* ep, const char* note, wchar_t out[MAX_PATH]);
