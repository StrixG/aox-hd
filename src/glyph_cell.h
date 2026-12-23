// One cell of the large font texture: pixels of a glyph, its shadow, smaller mip levels. No game or D3D dependencies.
#pragma once
#include <string.h>
#include <vector>

enum { kScaleUp = 4 };                                // the interface scale goes up to 300 %

struct GlyphCell {
    int w, h;
    std::vector<unsigned> px;                         // A8R8G8B8, colour not multiplied by alpha
    GlyphCell(int w, int h);
    unsigned* row(int y) { return &px[y * w]; }
    // 8-bit coverage at x, y, white, over the same shape in black moved by "shadow" pixels (0 = none)
    void draw(const unsigned char* src, int sw, int sh, int pitch, int x, int y, int shadow);
    void enlarge(const unsigned short* a4r4g4b4, int pitch);      // w/kScaleUp x h/kScaleUp pixels, smoothly
    void halve();
};
