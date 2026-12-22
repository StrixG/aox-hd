// The game's per-frame camera smoothing for any part n of a reference frame: n = 1 is the original step, and two
// steps n1, n2 give the same as one step n1 + n2.
#pragma once

// How much of the pending distance len to cover: the original covers rate * min(len, cap) per frame. cap 0 = none.
double smoothMove(double len, double cap, double rate, double n);
// Pitch and heading: x = angles, p = pending turn, home = angles the camera returns to (0 = it does not).
void smoothAngles(float x[2], float p[2], const float* home, double n);
