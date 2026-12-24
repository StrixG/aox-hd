#include "game_clock.h"
#include "hook.h"

static long long qpc() { LARGE_INTEGER t; QueryPerformanceCounter(&t); return t.QuadPart; }
static long long qpcFreq() { static long long f; if (!f) { LARGE_INTEGER t; QueryPerformanceFrequency(&t); f = t.QuadPart; } return f; }

double FrameClock::advance() {
    long long now = qpc(), before = last;
    last = now;
    if (!before) return 1;
    double n = (double)(now - before) * kRefFps / (double)qpcFreq();
    return n < 0 ? 0 : n > kMaxFrames ? kMaxFrames : n;
}
// ---- 1 ms GetTickCount for the game ----
// The system one advances in 15.6 ms steps, so above 64 FPS some frames saw no time pass and others too much: the
// camera scroll (0x44c340), GUI animations and water moved in jerks. Same epoch, never goes back.
static long long gStartQpc; static DWORD gStartMs;
static DWORD WINAPI HGetTickCount() { return gStartMs + (DWORD)((qpc() - gStartQpc) * 1000 / qpcFreq()); }
void installGameClock() {
    void** iat = (void**)at(0x9b1178);
    if (!*iat || *iat == (void*)HGetTickCount) return;
    gStartMs = GetTickCount(); gStartQpc = qpc(); qpcFreq();
    void* fn = (void*)HGetTickCount;
    patchBytes((unsigned)iat, 0, &fn, 4);
}
