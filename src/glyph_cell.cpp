#include "glyph_cell.h"

GlyphCell::GlyphCell(int w, int h) : w(w), h(h), px(w * h, 0x00ffffff) {}

void GlyphCell::draw(const unsigned char* src, int sw, int sh, int pitch, int x, int y, int shadow) {
    // a little too wide for the cell (rounded metrics): move it inside rather than cut it
    if (x < 0 || x + sw > w) { int right = w - sw; x = right < 0 ? right / 2 : x < 0 ? 0 : right; }
    for (int cy = 0; cy < h; cy++) for (int cx = 0; cx < w; cx++) {
        int gx = cx - x, gy = cy - y, sx = gx - shadow, sy = gy - shadow;
        unsigned a = gx >= 0 && gx < sw && gy >= 0 && gy < sh ? src[gy * pitch + gx] : 0;
        unsigned s = shadow && sx >= 0 && sx < sw && sy >= 0 && sy < sh ? src[sy * pitch + sx] : 0;
        unsigned sum = a + (s * (255 - a) + 127) / 255;
        unsigned grey = sum ? a * 255 / sum : shadow ? 0 : 255;       // empty pixels: colour of what they border on
        row(cy)[cx] = sum << 24 | grey << 16 | grey << 8 | grey;
    }
}
static unsigned channel(unsigned p, int c) { return (p >> c * 8 & 255); }
void GlyphCell::enlarge(const unsigned short* src, int pitch) {
    int n = kScaleUp, sw = w / n, sh = h / n;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        int fx = 2 * x + 1 - n, fy = 2 * y + 1 - n, d = 2 * n;         // position between source centres, in 1/d
        if (fx < 0) fx = 0;
        if (fy < 0) fy = 0;
        int x0 = fx / d, y0 = fy / d, ax = fx % d, ay = fy % d;
        unsigned sum[4] = { 0, 0, 0, 0 };                              // blue, green, red (times alpha), alpha
        for (int k = 0; k < 4; k++) {
            int cx = x0 + (k & 1), cy = y0 + (k >> 1);
            if (cx >= sw) cx = sw - 1;
            if (cy >= sh) cy = sh - 1;
            unsigned p = ((const unsigned short*)((const char*)src + cy * pitch))[cx];
            unsigned part = (k & 1 ? ax : d - ax) * (k >> 1 ? ay : d - ay), a = (p >> 12) * part;
            sum[3] += a;
            for (int c = 0; c < 3; c++) sum[c] += (p >> c * 4 & 15) * a;
        }
        unsigned out = (sum[3] * 17 + d * d / 2) / (d * d) << 24;
        for (int c = 0; c < 3; c++) out |= (sum[3] ? (sum[c] * 17 + sum[3] / 2) / sum[3] : 255) << c * 8;
        row(y)[x] = out;
    }
}
void GlyphCell::halve() {
    int nw = w / 2, nh = h / 2;
    for (int y = 0; y < nh; y++) for (int x = 0; x < nw; x++) {
        unsigned p[4] = { px[2 * y * w + 2 * x], px[2 * y * w + 2 * x + 1], px[(2 * y + 1) * w + 2 * x], px[(2 * y + 1) * w + 2 * x + 1] };
        unsigned a = 0, sum[3] = { 0, 0, 0 }, plain[3] = { 0, 0, 0 };
        for (int k = 0; k < 4; k++) { unsigned pa = p[k] >> 24; a += pa; for (int c = 0; c < 3; c++) { sum[c] += channel(p[k], c) * pa; plain[c] += channel(p[k], c); } }
        unsigned out = (a + 2) / 4 << 24;
        for (int c = 0; c < 3; c++) out |= (a ? (sum[c] + a / 2) / a : plain[c] / 4) << c * 8;
        px[y * nw + x] = out;                                          // written before it is read again: the target runs behind
    }
    w = nw; h = nh; px.resize(w * h);
}
