// Interface scale: the logical mode keeps the shape of the screen and at least 1280x1024, 100% changes nothing.
#include "../src/resolution.h"
#include <math.h>
#include <stdio.h>

int main() {
    static const int modes[][2] = { { 1280, 1024 }, { 1600, 1200 }, { 1680, 1050 }, { 1920, 1080 }, { 2560, 1080 }, { 2560, 1440 }, { 3440, 1440 },
                                    { 3840, 2160 }, { 5120, 1440 }, { 7680, 4320 }, { 1024, 768 } };
    for (auto& r : modes) {
        int before = r[0] + 1;
        for (int step = 0; step < 12; step++) {
            Mode m = logicalMode(r[0], r[1], step);
            bool ok = m.w == r[0] && m.h == r[1] && m.lw <= before && m.lw <= m.w && m.lh <= m.h && (step || m.lw == m.w);
            if (m.lw != m.w) ok = ok && m.lw >= 1280 && m.lh >= 1024 && fabs((double)m.lw / m.lh / ((double)m.w / m.h) - 1) < 0.001;
            else ok = ok && m.lh == m.h;
            if (!ok) { printf("test_scale: %dx%d step %d -> %dx%d FAILED\n", r[0], r[1], step, m.lw, m.lh); return 1; }
            before = m.lw;
        }
    }
    Mode m = logicalMode(3840, 2160, 4);
    if (m.lw != 1920 || m.lh != 1080) { printf("test_scale: 200%% FAILED\n"); return 1; }
    printf("test_scale: OK\n");
    return 0;
}
