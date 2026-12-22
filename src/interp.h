// Render interpolation between 30 Hz game ticks (see interp_track.h for the design).
#pragma once

void installInterpolation();
void interpFrameBegin();                              // called by the frame hook around the game's render
void interpFrameEnd();
