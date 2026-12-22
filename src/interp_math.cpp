#include "interp_math.h"
#include <math.h>

// m = diag(s) * R(q); a mirrored matrix gets negative scales
static bool decompose(const float* m, float* s, float* q) {
    float R[3][3];
    for (int i = 0; i < 3; i++) {
        s[i] = sqrtf(m[4*i]*m[4*i] + m[4*i+1]*m[4*i+1] + m[4*i+2]*m[4*i+2]);
        if (s[i] < 1e-6f) return false;
        for (int j = 0; j < 3; j++) R[i][j] = m[4*i+j] / s[i];
    }
    float d01 = R[0][0]*R[1][0] + R[0][1]*R[1][1] + R[0][2]*R[1][2];
    float d02 = R[0][0]*R[2][0] + R[0][1]*R[2][1] + R[0][2]*R[2][2];
    float d12 = R[1][0]*R[2][0] + R[1][1]*R[2][1] + R[1][2]*R[2][2];
    if (fabsf(d01) > 0.02f || fabsf(d02) > 0.02f || fabsf(d12) > 0.02f) return false;   // sheared
    float det = R[0][0]*(R[1][1]*R[2][2]-R[1][2]*R[2][1]) - R[0][1]*(R[1][0]*R[2][2]-R[1][2]*R[2][0]) + R[0][2]*(R[1][0]*R[2][1]-R[1][1]*R[2][0]);
    if (det < 0) for (int i = 0; i < 3; i++) { s[i] = -s[i]; for (int j = 0; j < 3; j++) R[i][j] = -R[i][j]; }   // mirrored
    float tr = R[0][0] + R[1][1] + R[2][2];
    if (tr > 0) { float k = sqrtf(tr + 1) * 2; q[3] = k / 4; q[0] = (R[2][1]-R[1][2]) / k; q[1] = (R[0][2]-R[2][0]) / k; q[2] = (R[1][0]-R[0][1]) / k; }
    else if (R[0][0] > R[1][1] && R[0][0] > R[2][2]) { float k = sqrtf(1 + R[0][0] - R[1][1] - R[2][2]) * 2; q[3] = (R[2][1]-R[1][2]) / k; q[0] = k / 4; q[1] = (R[0][1]+R[1][0]) / k; q[2] = (R[0][2]+R[2][0]) / k; }
    else if (R[1][1] > R[2][2]) { float k = sqrtf(1 + R[1][1] - R[0][0] - R[2][2]) * 2; q[3] = (R[0][2]-R[2][0]) / k; q[0] = (R[0][1]+R[1][0]) / k; q[1] = k / 4; q[2] = (R[1][2]+R[2][1]) / k; }
    else { float k = sqrtf(1 + R[2][2] - R[0][0] - R[1][1]) * 2; q[3] = (R[1][0]-R[0][1]) / k; q[0] = (R[0][2]+R[2][0]) / k; q[1] = (R[1][2]+R[2][1]) / k; q[2] = k / 4; }
    return true;
}
static void quatMul(float* o, const float* a, const float* b) {
    o[0] = a[3]*b[0] + a[0]*b[3] + a[1]*b[2] - a[2]*b[1];
    o[1] = a[3]*b[1] - a[0]*b[2] + a[1]*b[3] + a[2]*b[0];
    o[2] = a[3]*b[2] + a[0]*b[1] - a[1]*b[0] + a[2]*b[3];
    o[3] = a[3]*b[3] - a[0]*b[0] - a[1]*b[1] - a[2]*b[2];
}
// Position of the dual quaternion blend. qp and qc are in one hemisphere; the matrices act on row vectors, so the
// rotation applied to a point is the conjugate of q. dual = T * r (the usual 1/2 cancels out).
static void screwPos(float* o, const float* tp, const float* qp, const float* tc, const float* qc, float a) {
    float rp[4] = { -qp[0], -qp[1], -qp[2], qp[3] }, rc[4] = { -qc[0], -qc[1], -qc[2], qc[3] };
    float Tp[4] = { tp[0], tp[1], tp[2], 0 }, Tc[4] = { tc[0], tc[1], tc[2], 0 }, dp[4], dc[4], d[4], inv[4], t[4], n = 0;
    quatMul(dp, Tp, rp); quatMul(dc, Tc, rc);
    for (int i = 0; i < 4; i++) {
        float r = rp[i] + (rc[i] - rp[i]) * a;
        d[i] = dp[i] + (dc[i] - dp[i]) * a; inv[i] = i < 3 ? -r : r; n += r*r;
    }
    quatMul(t, d, inv);
    for (int i = 0; i < 3; i++) o[i] = t[i] / n;
}
static void blend(float* o, const float* p, const float* c, float a, bool screw) {
    bool affine = fabsf(p[3]) < 1e-4f && fabsf(p[7]) < 1e-4f && fabsf(p[11]) < 1e-4f && fabsf(p[15] - 1) < 1e-4f &&
                  fabsf(c[3]) < 1e-4f && fabsf(c[7]) < 1e-4f && fabsf(c[11]) < 1e-4f && fabsf(c[15] - 1) < 1e-4f;
    float sp[3], sc[3], qp[4], qc[4];
    if (!affine || !decompose(p, sp, qp) || !decompose(c, sc, qc)) {
        for (int i = 0; i < 16; i++) o[i] = p[i] + (c[i] - p[i]) * a;
        return;
    }
    if (qp[0]*qc[0] + qp[1]*qc[1] + qp[2]*qc[2] + qp[3]*qc[3] < 0) for (int i = 0; i < 4; i++) qc[i] = -qc[i];
    float q[4], n = 0;
    for (int i = 0; i < 4; i++) { q[i] = qp[i] + (qc[i] - qp[i]) * a; n += q[i]*q[i]; }
    n = 1.0f / sqrtf(n); float x = q[0]*n, y = q[1]*n, z = q[2]*n, w = q[3]*n;
    float R[3][3] = {
        { 1 - 2*(y*y + z*z), 2*(x*y - z*w),     2*(x*z + y*w) },
        { 2*(x*y + z*w),     1 - 2*(x*x + z*z), 2*(y*z - x*w) },
        { 2*(x*z - y*w),     2*(y*z + x*w),     1 - 2*(x*x + y*y) } };
    for (int i = 0; i < 3; i++) {
        float s = sp[i] + (sc[i] - sp[i]) * a;
        for (int j = 0; j < 3; j++) o[4*i+j] = R[i][j] * s;
        o[4*i+3] = 0;
    }
    if (screw) screwPos(o + 12, p + 12, qp, c + 12, qc, a);
    else for (int j = 0; j < 3; j++) o[12+j] = p[12+j] + (c[12+j] - p[12+j]) * a;
    o[15] = 1;
}
void lerpMat(float* o, const float* p, const float* c, float a) { blend(o, p, c, a, false); }
void screwMat(float* o, const float* p, const float* c, float a) { blend(o, p, c, a, true); }
