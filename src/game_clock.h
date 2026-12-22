// Time for code that used to count frames.
#pragma once

// Original per-frame constants (camera, score screen) are taken as "per 1/30 s": the camera scroll, the only part of
// that code that did use the time, counts in 0.03 per ms, i.e. its unit is one frame at 30 FPS.
const double kRefFps = 30;

// Reference frames passed since the previous call; the first call gives 1, a long pause is cut to kMaxFrames.
class FrameClock {
public:
    double advance();
private:
    static const int kMaxFrames = 8;
    long long last;                                   // static objects only: starts as 0
};
void installGameClock();
