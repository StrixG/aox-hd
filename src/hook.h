// Patching the game's code: byte patches, calls, jmp-hooks with a trampoline, vtable slots.
// A patch that cannot be applied (unexpected bytes, bad size) is skipped and reported in aoxhook.log next to the exe;
// no failures = no log file.
#pragma once
#include <windows.h>

// add a line to aoxhook.log
void logLine(const char* fmt, ...);
// overwrite n bytes; with expect != 0 only if the current bytes match
bool patchBytes(unsigned va, const void* expect, const void* repl, int n);
// replace n (>= 5) known bytes with "call fn" / "jmp fn", the rest is filled with nops
bool patchCall(unsigned va, const unsigned char* expect, int n, void* fn);
bool patchJump(unsigned va, const unsigned char* expect, int n, void* fn);
// redirect "call target" at va
bool redirectCall(unsigned va, unsigned target, void* fn);
// jmp-hook at va; the first n bytes (whole instructions, no relative branches) move to a trampoline, which is returned
// (n = 5..27: the bytes plus a 5-byte jmp back must fit in the 32-byte trampoline); 0 = not hooked
void* hookFn(unsigned va, const unsigned char* expect, int n, void* hook);
// replace a slot in the vtable of a COM / C++ object, *orig = the old function (kept if already set)
void hookSlot(void* obj, int idx, void* fn, void** orig);
