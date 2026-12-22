#pragma once

// o = state between the 4x4 matrices p and c: rigid transforms with nlerp rotation, sheared ones linearly
void lerpMat(float* o, const float* p, const float* c, float a);
// The same, but the position follows the screw motion between the keys (dual quaternion blend) instead of a straight
// line: screwMat(X*P, X*C) = X * screwMat(P, C), so bones rigidly attached to each other stay attached wherever their
// pivots are. For bones; world matrices stay on lerpMat, in step with the selection rings and HP bars.
void screwMat(float* o, const float* p, const float* c, float a);
