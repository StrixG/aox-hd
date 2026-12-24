// Patching the game's code: byte patches, calls, jmp-hooks with a trampoline, vtable slots.
// A patch that cannot be applied (unexpected bytes, bad size) is skipped and reported in aoxhook.log next to the exe;
// no failures = no log file.
#pragma once
#include <windows.h>

// The sources use the addresses of the Russian Exigo.exe. at() gives the address in the exe that is running: the same one or,
// for another build, its pair from the generated table addresses_<id>.inc. Every address must go through it.
unsigned at(unsigned va);
// id of the running build as in tools\paths.py: "ru14", "en14"
const char* gameId();

// add a line to aoxhook.log
void logLine(const char* fmt, ...);
// overwrite n bytes; with expect != 0 only if the current bytes match
bool patchBytes(unsigned va, const void* expect, const void* repl, int n);
// replace n (>= 5) known bytes with "call fn" / "jmp fn", the rest is filled with nops
bool patchCall(unsigned va, const unsigned char* expect, int n, void* fn);
bool patchJump(unsigned va, const unsigned char* expect, int n, void* fn);
// redirect "call target" at va
bool redirectCall(unsigned va, unsigned target, void* fn);
// replace "call [iat]" at va, iat = the import's slot
bool redirectImport(unsigned va, unsigned iat, void* fn);
// jmp-hook at va; the first n bytes (whole instructions, no relative branches) move to a trampoline, which is returned
// (n = 5..27: the bytes plus a 5-byte jmp back must fit in the 32-byte trampoline); 0 = not hooked
void* hookFn(unsigned va, const unsigned char* expect, int n, void* hook);
// replace a slot in the vtable of a COM / C++ object, *orig = the old function (kept if already set)
void hookSlot(void* obj, int idx, void* fn, void** orig);
