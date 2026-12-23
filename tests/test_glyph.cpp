// Cells of the large font texture: position, shadow, mip levels, enlarged icons.
#include "../src/glyph_cell.h"
#include <stdio.h>
static int bad;
static void check(bool ok, const char* what) { if (!ok) { bad++; printf("test_glyph: %s FAILED\n", what); } }
int main() {
    unsigned char box[8 * 8]; memset(box, 255, sizeof box);
    GlyphCell c(32, 32); c.draw(box, 8, 8, 8, 8, 4, 4);
    check(c.row(4)[8] == 0xffffffff && c.row(11)[15] == 0xffffffff, "glyph");
    check(c.row(12)[16] == 0xff000000 && c.row(4)[7] >> 24 == 0 && c.row(7)[17] >> 24 == 0, "shadow");
    c.halve(); check(c.w == 16 && c.row(2)[4] == 0xffffffff && c.row(6)[8] == 0xff000000 && c.row(2)[3] >> 24 == 0, "level 1");
    c.halve(); check(c.w == 8 && c.row(1)[2] == 0xffffffff && c.row(3)[4] == 0xff000000 && c.row(1)[1] >> 24 == 0, "level 2");
    GlyphCell e(8, 8); e.draw(box, 8, 8, 8, 3, 0, 0); check(e.row(0)[0] == 0xffffffff && e.row(0)[7] == 0xffffffff, "moved inside");
    unsigned short icon[4] = { 0xff00, 0xff00, 0x0fff, 0x0fff };                        // red above, below fully transparent white
    GlyphCell i(8, 8); i.enlarge(icon, 4);
    bool red = true; for (int y = 0; y < 6; y++) for (int x = 0; x < 8; x++) red &= (i.row(y)[x] >> 24 == 0) || (i.row(y)[x] & 0xffffff) == 0xff0000;
    check(red && i.row(0)[0] == 0xffff0000 && i.row(7)[0] >> 24 == 0, "icon");
    if (!bad) printf("test_glyph: OK\n");
    return bad != 0;
}
