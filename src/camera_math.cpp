#include "camera_math.h"
#include <math.h>

static const double kDone = 0.001;                    // the rest is covered at once
double smoothMove(double len, double cap, double rate, double n) {
    if (len <= kDone) return len;
    double moved = 0;
    if (cap > 0 && len > cap) {                       // constant speed while the distance is above the cap
        double k = (len - cap) / (cap * rate);
        if (k > n) k = n;
        moved = k * cap * rate; n -= k;
    }
    return moved + (len - moved) * (1 - pow(1 - rate, n));
}
// Original frame: x += 0.8 p; p *= 0.2 (p counts as 25 at most); then, with a home, p += 0.2 (home - x).
// With e = x - home that is (e, p) -> M (e, p), M = [1 0.8; -0.2 0.04], so a part of a frame is a power of M:
// M^n = (l1^n (M - l2) - l2^n (M - l1)) / (l1 - l2) with its eigenvalues l1, l2.
static const double kCap = 25, kRate = 0.8, kHome = 0.2;
void smoothAngles(float x[2], float p[2], const float* home, double n) {
    double len = sqrt((double)p[0] * p[0] + (double)p[1] * p[1]);
    if (len > kCap) {
        double k = (len - kCap) / (kCap * kRate);
        if (k > n) k = n;
        for (int i = 0; i < 2; i++) {
            double d = p[i] / len * kCap * kRate * k, back = home ? kHome * k * (home[i] - x[i] - d / 2) : 0;
            x[i] = (float)(x[i] + d); p[i] = (float)(p[i] - d + back);
        }
        n -= k;
    }
    if (!home) {
        len = sqrt((double)p[0] * p[0] + (double)p[1] * p[1]);
        if (len <= 0) return;
        double part = smoothMove(len, 0, kRate, n) / len;
        for (int i = 0; i < 2; i++) { double d = p[i] * part; x[i] = (float)(x[i] + d); p[i] = (float)(p[i] - d); }
        return;
    }
    static const double m00 = 1, m01 = kRate, m10 = -kHome, m11 = (1 - kRate) - kHome * kRate;
    static const double half = (m00 + m11) / 2, root = sqrt(half * half - (m00 * m11 - m01 * m10));
    static const double l1 = half + root, l2 = half - root;
    double a = pow(l1, n) / (l1 - l2), b = pow(l2, n) / (l1 - l2);
    bool done = true;
    for (int i = 0; i < 2; i++) {
        double e = (double)x[i] - home[i], q = p[i];
        double e2 = a * ((m00 - l2) * e + m01 * q) - b * ((m00 - l1) * e + m01 * q);
        double q2 = a * (m10 * e + (m11 - l2) * q) - b * (m10 * e + (m11 - l1) * q);
        x[i] = (float)(home[i] + e2); p[i] = (float)q2;
        if (fabs(e2) > kDone || fabs(q2) > kDone) done = false;
    }
    if (done) for (int i = 0; i < 2; i++) { x[i] = home[i]; p[i] = 0; }
}
