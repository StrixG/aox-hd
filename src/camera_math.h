// The game's per-frame camera smoothing for any part n of a reference frame: n = 1 is the original step, and two
// steps n1, n2 give the same as one step n1 + n2.
#pragma once

struct CameraKey { float pos[3], u[3], v[3], fov, zn, zf; };       // u, v: unit vectors at right angles
// The camera between k[1] and k[2] (part 0..1); k[0] and k[3] are the keys around them. false = the film cuts there.
bool blendKeys(CameraKey* r, const CameraKey k[4], float part);

// How much of the pending distance len to cover: the original covers rate * min(len, cap) per frame. cap 0 = none.
double smoothMove(double len, double cap, double rate, double n);
// Pitch and heading: x = angles, p = pending turn, home = angles the camera returns to (0 = it does not).
void smoothAngles(float x[2], float p[2], const float* home, double n);
