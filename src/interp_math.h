#pragma once

// o = state between the 4x4 matrices p and c: rigid transforms with nlerp rotation, anything else (shear, mirror) linearly
void lerpMat(float* o, const float* p, const float* c, float a);
