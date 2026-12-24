#include "font_hires.h"
#include "glyph_cell.h"
#include "hook.h"

// ---- glyphs ----
// The GUI fonts rasterize a glyph with the FreeType inside the exe when it is first needed (0x6f5d50) and keep it in 128x128
// A4R4G4B4 textures; sizes and positions are whole logical pixels. All that stays. For every glyph (and every icon put
// among them, 0x6f5fa0) the same cell is also filled in a texture kScaleUp times larger with mip levels, hung on the game's
// texture as private data, so it lives as long as that. The texture coordinates are the same, so at drawing time it is
// enough to exchange the texture (gui_scale.cpp).
static const GUID kGuid = { 0x6a0f7d13, 0x51c2, 0x4b0e, { 0x9a, 0x37, 0x2d, 0x44, 0x0c, 0x8e, 0x61, 0xf5 } };

struct Slot { char pad0[0x4c]; int rows, width, pitch; const unsigned char* buffer; char pad5c[8]; int left, top; };      // FT_GlyphSlotRec
struct Size { char pad0[0x18]; int ascender, descender, height; };                                                       // FT_SizeRec
struct Face { char pad0[0x54]; Slot* slot; Size* size; };                                                                // FT_FaceRec
struct Texture { char pad0[0xc]; IDirect3DTexture9* d3d; char pad10[0x8c - 0x10]; void* parent; };                       // the engine's
struct Glyph { Texture* tex; int l, t, r, b, advance, left; };
struct Font { Face* face; void* mgr; char cache[0x24 - 8]; int extra; char pad28[4]; int size, pad; int trim; bool shadow; char pad39[3];
              int l, t, r, b; char pad4c[0x5c - 0x4c]; Texture* tex; };                                                  // l..b = the cell given last
static_assert(sizeof(Slot) == 0x6c && offsetof(Texture, parent) == 0x8c && offsetof(Font, tex) == 0x5c && offsetof(Font, l) == 0x3c, "font layout");
typedef int (__cdecl *PFNLOADCHAR)(Face*, unsigned ch, int flags);                                                        // FT_Load_Char
typedef int (__cdecl *PFNSETSIZE)(Face*, int w, int h, unsigned resX, unsigned resY);                                     // FT_Set_Char_Size, 26.6
static const PFNLOADCHAR loadChar = (PFNLOADCHAR)at(0x9252e0);
static const PFNSETSIZE setSize = (PFNSETSIZE)at(0x923eb0);
enum { LOAD_RENDER = 4, LEVELS = 3 };                                                                                    // 4x, 2x, 1x

static IDirect3DTexture9* large(Texture* t, bool create) {                                                               // with a reference
    if (!t || !t->d3d || t->parent) return 0;
    IDirect3DTexture9* big = 0; DWORD n = sizeof big;
    if (SUCCEEDED(t->d3d->GetPrivateData(kGuid, &big, &n))) return big;
    if (!create) return 0;
    D3DSURFACE_DESC sd; IDirect3DDevice9* d = 0;
    if (FAILED(t->d3d->GetLevelDesc(0, &sd)) || FAILED(t->d3d->GetDevice(&d))) return 0;
    if (FAILED(d->CreateTexture(sd.Width * kScaleUp, sd.Height * kScaleUp, LEVELS, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &big, 0))) big = 0;
    d->Release();
    if (!big) return 0;
    for (int i = 0; i < LEVELS; i++) {
        D3DLOCKED_RECT lr; if (FAILED(big->LockRect(i, &lr, 0, 0))) continue;
        memset(lr.pBits, 0, lr.Pitch * (sd.Height * kScaleUp >> i));
        big->UnlockRect(i);
    }
    if (FAILED(t->d3d->SetPrivateData(kGuid, big, sizeof(IUnknown*), D3DSPD_IUNKNOWN))) { big->Release(); return 0; }
    return big;
}
static void store(Texture* t, int l, int top, GlyphCell& c) {
    IDirect3DTexture9* big = large(t, true);
    if (!big) return;
    for (int i = 0; i < LEVELS; i++) {
        if (i) c.halve();
        RECT r = { l * kScaleUp >> i, top * kScaleUp >> i }; r.right = r.left + c.w; r.bottom = r.top + c.h;
        D3DLOCKED_RECT lr; if (FAILED(big->LockRect(i, &lr, &r, 0))) break;
        for (int y = 0; y < c.h; y++) memcpy((char*)lr.pBits + y * lr.Pitch, c.row(y), c.w * 4);
        big->UnlockRect(i);
    }
    big->Release();
}
static int cellBottom(int b) { return b < 128 ? b + 1 : 128; }                                                           // the game draws one row more

static void addGlyph(Font* f, unsigned ch, const Glyph* g) {
    Face* face = f->face; Slot* s = face->slot;
    if (g->r <= g->l || g->b <= g->t || g->r > 128 || g->b > 128) return;
    // the game puts the bitmap at column l + pad and row t + max(0, ascender - top + extra)
    int row = (face->size->ascender >> 6) - s->top + f->extra, left = s->left, top = s->top;
    if (row < 0) row = 0;
    if (setSize(face, 0, f->size * kScaleUp << 6, 0, 0) == 0 && loadChar(face, ch, LOAD_RENDER) == 0) {
        GlyphCell c(( g->r - g->l) * kScaleUp, (cellBottom(g->b) - g->t) * kScaleUp);
        int x = (f->pad - left) * kScaleUp + s->left, y = (row + top) * kScaleUp - s->top;
        c.draw(s->buffer, s->width, s->rows, s->pitch, x, y, f->pad > 0 && f->shadow ? kScaleUp : 0);
        store(g->tex, g->l, g->t, c);
    }
    setSize(face, 0, f->size << 6, 0, 0);
}
// 0x6f5f78: the finished glyph goes into the cache, a member at +8 of the font
static void* __fastcall HCacheGlyph(void* cache, void*, void* out, unsigned* ch, Glyph* g) {
    void* r = ((void* (__fastcall*)(void*, void*, void*, unsigned*, Glyph*))at(0x6f5c80))(cache, 0, out, ch, g);
    addGlyph((Font*)((char*)cache - 8), *ch, g);
    return r;
}
// icons are finished pictures of the game's size: they are only enlarged
typedef void (__fastcall *PFNICON)(Font*, void*, int ch, void* picture);
static PFNICON oIcon;
static void __fastcall HIcon(Font* f, void*, int ch, void* picture) {
    oIcon(f, 0, ch, picture);
    if (!f->tex || !f->tex->d3d || f->r <= f->l || f->b <= f->t || f->r > 128 || f->b > 128) return;
    RECT r = { f->l, f->t, f->r, cellBottom(f->b) };
    D3DLOCKED_RECT lr; D3DSURFACE_DESC sd;
    if (FAILED(f->tex->d3d->GetLevelDesc(0, &sd)) || sd.Format != D3DFMT_A4R4G4B4 || FAILED(f->tex->d3d->LockRect(0, &lr, &r, D3DLOCK_READONLY))) return;
    GlyphCell c((r.right - r.left) * kScaleUp, (r.bottom - r.top) * kScaleUp);
    c.enlarge((const unsigned short*)lr.pBits, lr.Pitch);
    f->tex->d3d->UnlockRect(0);
    store(f->tex, r.left, r.top, c);
}
void installHiresFonts() {
    redirectCall(at(0x6f5f78), at(0x6f5c80), (void*)HCacheGlyph);
    static const unsigned char pIcon[] = { 0x83, 0xec, 0x6c, 0x53, 0x55 };                                                // sub esp,6ch; push ebx; push ebp
    oIcon = (PFNICON)hookFn(at(0x6f5fa0), pIcon, sizeof pIcon, (void*)HIcon);
}

// ---- drawing ----
static const D3DSAMPLERSTATETYPE kStates[] = { D3DSAMP_MINFILTER, D3DSAMP_MAGFILTER, D3DSAMP_MIPFILTER, D3DSAMP_MIPMAPLODBIAS, D3DSAMP_MAXMIPLEVEL };
static DWORD gOld[5];
IDirect3DBaseTexture9* beginHiresFont(IDirect3DDevice9* d) {
    IDirect3DBaseTexture9* t = 0;
    if (FAILED(d->GetTexture(0, &t)) || !t) return 0;
    IDirect3DTexture9* big = 0; DWORD n = sizeof big;
    if (FAILED(t->GetPrivateData(kGuid, &big, &n))) { t->Release(); return 0; }
    float bias = -0.6f;                                                                                                   // sharper than the exact level
    DWORD want[5] = { D3DTEXF_LINEAR, D3DTEXF_LINEAR, D3DTEXF_LINEAR, *(DWORD*)&bias, 0 };
    for (int i = 0; i < 5; i++) { d->GetSamplerState(0, kStates[i], &gOld[i]); d->SetSamplerState(0, kStates[i], want[i]); }
    d->SetTexture(0, big); big->Release();
    return t;
}
void endHiresFont(IDirect3DDevice9* d, IDirect3DBaseTexture9* old) {
    d->SetTexture(0, old); old->Release();
    for (int i = 0; i < 5; i++) d->SetSamplerState(0, kStates[i], gOld[i]);
}
