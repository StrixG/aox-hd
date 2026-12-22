// screwMat: a tool rigidly attached to a hand must stay attached between the keys, wherever the two pivots are.
#include "../src/interp_math.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static void mul(float* o, const float* a, const float* b) {
    float r[16];
    for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) { r[4*i+j] = 0; for (int k = 0; k < 4; k++) r[4*i+j] += a[4*i+k] * b[4*k+j]; }
    memcpy(o, r, sizeof r);
}
// rotations about x, y, z (degrees), uniform scale (negative = mirrored), translation
static void make(float* o, float x, float y, float z, float s, float tx, float ty, float tz) {
    float k = 3.14159265f / 180, cx = cosf(x*k), sx = sinf(x*k), cy = cosf(y*k), sy = sinf(y*k), cz = cosf(z*k), sz = sinf(z*k);
    float X[16] = { s,0,0,0, 0,s*cx,s*sx,0, 0,-s*sx,s*cx,0, 0,0,0,1 }, Y[16] = { cy,0,-sy,0, 0,1,0,0, sy,0,cy,0, 0,0,0,1 };
    float Z[16] = { cz,sz,0,0, -sz,cz,0,0, 0,0,1,0, tx,ty,tz,1 };
    mul(o, X, Y); mul(o, o, Z);
}
static float dist(const float* a, const float* b) {
    float m = 0; for (int i = 0; i < 16; i++) m = fmaxf(m, fabsf(a[i] - b[i])); return m;
}
typedef void (*BLEND)(float*, const float*, const float*, float);
static float worstGap(BLEND f, float mirror) {              // largest |tool - attach * hand| over swings and weights
    float worst = 0;
    for (int deg = 0; deg <= 170; deg += 10) for (int k = 0; k <= 8; k++) {
        float A[16], B[16], X[16], TA[16], TB[16], hand[16], tool[16], want[16];
        make(A, 20, -35, 10, 1, 0.4f, 0.2f, 1.1f);
        make(B, 20 + deg * 0.3f, -35, 10 + (float)deg, 1, 0.7f, 0.1f, 1.4f);
        make(X, 70, 15, -40, 1.2f * mirror, 0.8f, -0.5f, 0.3f);
        mul(TA, X, A); mul(TB, X, B);
        f(hand, A, B, k / 8.0f); f(tool, TA, TB, k / 8.0f); mul(want, X, hand);
        worst = fmaxf(worst, dist(tool, want));
        if (k == 0) worst = fmaxf(worst, dist(tool, TA));   // the keys themselves are reproduced
        if (k == 8) worst = fmaxf(worst, dist(tool, TB));
    }
    return worst;
}
int main() {
    float screw = worstGap(screwMat, 1), mirrored = worstGap(screwMat, -1), straight = worstGap(lerpMat, 1);
    float A[16], B[16], M[16];
    make(A, 0, 0, 30, 1, 1, 2, 3); make(B, 0, 0, 30, 1, 3, 2, 7); screwMat(M, A, B, 0.25f);
    float line = fabsf(M[12] - 1.5f) + fabsf(M[13] - 2) + fabsf(M[14] - 4);   // no rotation = a straight line
    printf("test_interp: gap screw %.6f, mirrored %.6f, straight %.3f\n", screw, mirrored, straight);
    if (screw > 1e-4f || mirrored > 1e-4f || line > 1e-4f || straight < 0.1f) { printf("test_interp: FAILED\n"); return 1; }
    return 0;
}
