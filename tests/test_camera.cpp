// Camera smoothing: a step of one reference frame must be the original one, and the path must not depend on the FPS.
#include "../src/camera_math.h"
#include <math.h>
#include <stdio.h>

static const float kHome[2] = { 55, 0 };
struct State { float x[2], p[2]; };
static void original(State& s, bool home) {                 // 0x4b2b80 + 0x4b2d10 without the snapping of small rests
    double len = sqrt((double)s.p[0] * s.p[0] + (double)s.p[1] * s.p[1]);
    double part = len > 25 ? 25 * 0.8 / len : 0.8;
    for (int i = 0; i < 2; i++) { double d = s.p[i] * part; s.x[i] += (float)d; s.p[i] -= (float)d; if (home) s.p[i] += (kHome[i] - s.x[i]) * 0.2f; }
}
// seconds with the turn key (5 degrees per reference frame) held, then released; largest distance to the 30 FPS path
static float run(int fps, bool home, float key, float start) {
    State a = { { 55, 0 }, { start / 2, start } }, b = a; float worst = 0;
    int per = fps / 30;
    for (int f = 0; f < 60; f++) {
        float u = f < 30 ? key : 0;
        a.p[1] += u; original(a, home);
        for (int k = 0; k < per; k++) { b.p[1] += u / per; smoothAngles(b.x, b.p, home ? kHome : 0, 1.0 / per); }
        for (int i = 0; i < 2; i++) worst = fmaxf(worst, fabsf(a.x[i] - b.x[i]));
    }
    return worst;
}
// recorded camera: a turn of 1 degree per key stays a turn, the vectors stay unit and square, cuts are not blended
static CameraKey keyAt(float deg, float x) {
    float a = deg * 0.01745329252f;
    CameraKey k = { { x, 2, 3 }, { cosf(a), 0, sinf(a) }, { 0, 1, 0 }, 1, 0.1f, 100 };
    return k;
}
static bool recorded() {
    CameraKey k[4], r;
    for (int i = 0; i < 4; i++) k[i] = keyAt((float)i, (float)i);
    if (!blendKeys(&r, k, 0.25f)) return false;
    CameraKey want = keyAt(1.25f, 1.25f);
    for (int i = 0; i < 10; i++) if (fabsf(r.pos[i] - want.pos[i]) > 1e-4f) return false;
    k[2] = keyAt(2, 80); k[3] = keyAt(3, 81);
    if (blendKeys(&r, k, 0.5f)) return false;                               // jumps to another place
    k[2] = keyAt(90, 2); k[3] = keyAt(91, 3);
    if (blendKeys(&r, k, 0.5f)) return false;                               // looks another way
    for (int i = 0; i < 4; i++) k[i] = keyAt(5, 5);
    return blendKeys(&r, k, 0.5f) && r.pos[0] == 5;                          // stands still
}
int main() {
    if (!recorded()) { printf("test_camera: recorded camera FAILED\n"); return 1; }
    bool ok = true;
    for (int home = 0; home < 2; home++) {
        float same = run(30, home != 0, 5, 3), turn = 0, impulse = 0;
        static const int kFps[] = { 60, 120, 240, 990 };
        for (int fps : kFps) { turn = fmaxf(turn, run(fps, home != 0, 5, 0)); impulse = fmaxf(impulse, run(fps, home != 0, 0, 10)); }
        printf("test_camera: home %d: 30 FPS %.4f, held key %.2f of 25+ degrees, one turn %.4f\n", home, same, turn, impulse);
        ok = ok && same < 0.01f && turn < 4 && impulse < 0.01f;   // a held key: spread over the frame instead of given at its start
    }
    for (double len = 0.5; len < 100; len *= 1.7) {           // n1 + n2 = one step, a short rest = the original fraction
        double whole = smoothMove(len, 12, 0.6, 2), left = len, cut = 0;
        for (int i = 0; i < 20; i++) { double d = smoothMove(left, 12, 0.6, 0.1); left -= d; cut += d; }
        if (fabs(whole - cut) > 1e-6) { printf("test_camera: %f split %f\n", whole, cut); ok = false; }
        if (len < 12 && fabs(smoothMove(len, 12, 0.6, 1) - len * 0.6) > 1e-9) ok = false;
    }
    if (!ok) printf("test_camera: FAILED\n");
    return ok ? 0 : 1;
}
