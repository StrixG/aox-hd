#include "gui_scale.h"
#include "font_hires.h"
#include "hook.h"
#include "resolution.h"

// ---- interface scale ----
// 3D views only need their viewport and Clear rectangles scaled: they are rendered at the full resolution. The 2D part is
// drawn with ready screen coordinates (D3DFVF_XYZRHW, from user memory and from vertex buffers). For those draws the same
// vertices are read through a declaration that calls the position ordinary, and a small vertex shader scales it, so no
// vertex has to be copied. Textures drawn into other render targets are left alone.
typedef HRESULT (STDMETHODCALLTYPE *PFNSETRT)(IDirect3DDevice9*, DWORD, IDirect3DSurface9*);
typedef HRESULT (STDMETHODCALLTYPE *PFNCLEAR)(IDirect3DDevice9*, DWORD, const D3DRECT*, DWORD, D3DCOLOR, float, DWORD);
typedef HRESULT (STDMETHODCALLTYPE *PFNSETVP)(IDirect3DDevice9*, const D3DVIEWPORT9*);
typedef HRESULT (STDMETHODCALLTYPE *PFNGETVP)(IDirect3DDevice9*, D3DVIEWPORT9*);
typedef HRESULT (STDMETHODCALLTYPE *PFNDP)(IDirect3DDevice9*, D3DPRIMITIVETYPE, UINT, UINT);
typedef HRESULT (STDMETHODCALLTYPE *PFNDIP)(IDirect3DDevice9*, D3DPRIMITIVETYPE, INT, UINT, UINT, UINT, UINT);
typedef HRESULT (STDMETHODCALLTYPE *PFNDPUP)(IDirect3DDevice9*, D3DPRIMITIVETYPE, UINT, const void*, UINT);
static PFNSETRT oSetRT; static PFNCLEAR oClear; static PFNSETVP oSetVP; static PFNGETVP oGetVP; static PFNDP oDP; static PFNDIP oDIP;
static PFNDPUP oDPUP;

static bool gScaled, gOnBack = true;                  // back buffer larger than the logical mode; it is the render target
static D3DVIEWPORT9 gLogVp, gRealVp;
static bool active() { return gScaled && gOnBack; }

static LONG edgeX(LONG x) { return (LONG)(((long long)x * gMode.w * 2 + gMode.lw) / (2 * gMode.lw)); }   // rounded: neighbours stay neighbours
static LONG edgeY(LONG y) { return (LONG)(((long long)y * gMode.h * 2 + gMode.lh) / (2 * gMode.lh)); }
static void fullViewport() {
    D3DVIEWPORT9 l = { 0, 0, (DWORD)gMode.lw, (DWORD)gMode.lh, 0, 1 }, r = { 0, 0, (DWORD)gMode.w, (DWORD)gMode.h, 0, 1 };
    gLogVp = l; gRealVp = r;
}
static HRESULT STDMETHODCALLTYPE HSetRT(IDirect3DDevice9* d, DWORD i, IDirect3DSurface9* s) {
    HRESULT r = oSetRT(d, i, s);
    if (SUCCEEDED(r) && i == 0 && s && gScaled) {
        D3DSURFACE_DESC sd;
        gOnBack = SUCCEEDED(s->GetDesc(&sd)) && (int)sd.Width == gMode.w && (int)sd.Height == gMode.h;
        if (gOnBack) fullViewport();                  // the runtime resets the viewport to the whole target
    }
    return r;
}
static HRESULT STDMETHODCALLTYPE HSetVP(IDirect3DDevice9* d, const D3DVIEWPORT9* vp) {
    if (!active() || !vp) return oSetVP(d, vp);
    D3DVIEWPORT9 v = *vp;
    v.X = edgeX(vp->X); v.Y = edgeY(vp->Y);
    v.Width = edgeX(vp->X + vp->Width) - v.X; v.Height = edgeY(vp->Y + vp->Height) - v.Y;
    HRESULT r = oSetVP(d, &v);
    if (SUCCEEDED(r)) { gLogVp = *vp; gRealVp = v; }
    return r;
}
static HRESULT STDMETHODCALLTYPE HGetVP(IDirect3DDevice9* d, D3DVIEWPORT9* vp) {
    if (!active() || !vp) return oGetVP(d, vp);
    *vp = gLogVp;
    return D3D_OK;
}
static HRESULT STDMETHODCALLTYPE HClear(IDirect3DDevice9* d, DWORD n, const D3DRECT* rc, DWORD fl, D3DCOLOR c, float z, DWORD st) {
    D3DRECT b[16];
    if (!active() || !n || !rc || n > 16) return oClear(d, n, rc, fl, c, z, st);
    for (DWORD i = 0; i < n; i++) { b[i].x1 = edgeX(rc[i].x1); b[i].x2 = edgeX(rc[i].x2); b[i].y1 = edgeY(rc[i].y1); b[i].y2 = edgeY(rc[i].y2); }
    return oClear(d, n, b, fl, c, z, st);
}

// ---- the vertex shader, one per vertex format ----
enum { C0 = 250 };                                    // constants the engine does not use: scale, offset, white, black
struct Program { DWORD fvf; IDirect3DVertexDeclaration9* decl; IDirect3DVertexShader9* vs; };
static Program gProg[8]; static int gProgs;
static const Program* program(IDirect3DDevice9* d, DWORD fvf) {
    for (int i = 0; i < gProgs; i++) if (gProg[i].fvf == fvf) return gProg[i].vs ? &gProg[i] : 0;
    if (gProgs == 8) return 0;
    Program* p = &gProg[gProgs++]; p->fvf = fvf; p->decl = 0; p->vs = 0;
    int tex = (fvf & D3DFVF_TEXCOUNT_MASK) >> D3DFVF_TEXCOUNT_SHIFT;
    if (tex > 4 || (fvf & (D3DFVF_NORMAL | D3DFVF_PSIZE))) return 0;
    enum : DWORD { V = 0x90e40000, V_DCL = 0x900f0000, C = 0xa0e40000, MOV = 0x02000001, DCL = 0x0200001f };
    D3DVERTEXELEMENT9 e[8]; int n = 0; WORD at = 16;
    DWORD c[64]; int k = 0;
    c[k++] = 0xfffe0200;                                                             // vs_2_0
    #define ELEMENT(type, usage, index, size) { D3DVERTEXELEMENT9 x = { 0, at, (BYTE)(type), 0, (BYTE)(usage), (BYTE)(index) }; e[n] = x; at += (size); \
        c[k++] = DCL; c[k++] = 0x80000000 | (usage) | (index) << 16; c[k++] = V_DCL | n; n++; }
    at = 0; ELEMENT(D3DDECLTYPE_FLOAT4, D3DDECLUSAGE_POSITION, 0, 16)
    int diffuse = 0, specular = 0, coord[4];
    if (fvf & D3DFVF_DIFFUSE) { diffuse = n; ELEMENT(D3DDECLTYPE_D3DCOLOR, D3DDECLUSAGE_COLOR, 0, 4) }
    if (fvf & D3DFVF_SPECULAR) { specular = n; ELEMENT(D3DDECLTYPE_D3DCOLOR, D3DDECLUSAGE_COLOR, 1, 4) }
    for (int i = 0; i < tex; i++) {
        static const int kFloats[4] = { 2, 3, 4, 1 };                                // D3DFVF_TEXTUREFORMAT2, 3, 4, 1
        int f = kFloats[fvf >> (16 + i * 2) & 3];
        coord[i] = n; ELEMENT(D3DDECLTYPE_FLOAT1 + f - 1, D3DDECLUSAGE_TEXCOORD, i, f * 4)
    }
    #undef ELEMENT
    D3DVERTEXELEMENT9 end = D3DDECL_END(); e[n] = end;
    c[k++] = 0x03000005; c[k++] = 0x800f0000; c[k++] = V; c[k++] = C | C0;                                    // mul r0, v0, scale
    c[k++] = 0x03000002; c[k++] = 0xc00f0000; c[k++] = 0x80e40000; c[k++] = C | (C0 + 1);                       // add oPos, r0, offset (one constant per instruction)
    c[k++] = MOV; c[k++] = 0xd00f0000; c[k++] = diffuse ? V | diffuse : C | (C0 + 2);                       // oD0
    c[k++] = MOV; c[k++] = 0xd00f0001; c[k++] = specular ? V | specular : C | (C0 + 3);                     // oD1
    c[k++] = MOV; c[k++] = 0xc00f0001; c[k++] = specular ? 0x90ff0000 | specular : 0xa0ff0000 | (C0 + 2);   // oFog = specular alpha
    for (int i = 0; i < tex; i++) { c[k++] = MOV; c[k++] = 0xe00f0000 | i; c[k++] = V | coord[i]; }         // oT0...
    c[k++] = 0x0000ffff;
    if (FAILED(d->CreateVertexDeclaration(e, &p->decl)) || FAILED(d->CreateVertexShader(c, &p->vs))) {
        p->vs = 0;
        logLine("interface scale: no vertex shader for format 0x%x", fvf);
        return 0;
    }
    return p;
}
static IDirect3DBaseTexture9* gFontTex;                // the game's texture while the large font is set
static DWORD gMin, gMag;                                   // the game's filters: it draws the GUI 1:1 and asks for none
// The vertex format is asked from the device: hooks of SetFVF and the like are unreliable, the runtime exchanges those
// vtable entries itself. Returns the format to restore, 0 = not a 2D draw.
static DWORD begin2D(IDirect3DDevice9* d) {
    DWORD fvf = 0;
    if (!active() || !gRealVp.Width || !gRealVp.Height || FAILED(d->GetFVF(&fvf)) || (fvf & D3DFVF_POSITION_MASK) != D3DFVF_XYZRHW) return 0;
    const Program* p = program(d, fvf);
    if (!p) return 0;
    // logical pixel centre x -> (x + 0.5) * scale - 0.5 -> clip space of the current viewport
    float sx = (float)gMode.w / gMode.lw, sy = (float)gMode.h / gMode.lh, kx = 2.0f / gRealVp.Width, ky = 2.0f / gRealVp.Height;
    float c[4][4] = { { sx * kx, -sy * ky, 1, 0 },
                      { (0.5f * sx - 0.5f - gRealVp.X) * kx - 1, 1 - (0.5f * sy - 0.5f - gRealVp.Y) * ky, 0, 1 },
                      { 1, 1, 1, 1 }, { 0, 0, 0, 0 } };
    d->SetVertexShaderConstantF(C0, c[0], 4);
    d->SetVertexDeclaration(p->decl); d->SetVertexShader(p->vs);
    gFontTex = beginHiresFont(d);
    if (!gFontTex) {
        d->GetSamplerState(0, D3DSAMP_MINFILTER, &gMin); d->GetSamplerState(0, D3DSAMP_MAGFILTER, &gMag);
        d->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR); d->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    }
    return fvf;
}
static void end2D(IDirect3DDevice9* d, DWORD fvf) {
    if (gFontTex) { endHiresFont(d, gFontTex); gFontTex = 0; }
    else { d->SetSamplerState(0, D3DSAMP_MINFILTER, gMin); d->SetSamplerState(0, D3DSAMP_MAGFILTER, gMag); }
    d->SetVertexShader(0); d->SetFVF(fvf);
}
static HRESULT STDMETHODCALLTYPE HDP(IDirect3DDevice9* d, D3DPRIMITIVETYPE t, UINT s, UINT n) {
    DWORD on = begin2D(d); HRESULT r = oDP(d, t, s, n); if (on) end2D(d, on); return r;
}
static HRESULT STDMETHODCALLTYPE HDIP(IDirect3DDevice9* d, D3DPRIMITIVETYPE t, INT b, UINT m, UINT v, UINT s, UINT n) {
    DWORD on = begin2D(d); HRESULT r = oDIP(d, t, b, m, v, s, n); if (on) end2D(d, on); return r;
}
static HRESULT STDMETHODCALLTYPE HDPUP(IDirect3DDevice9* d, D3DPRIMITIVETYPE t, UINT n, const void* v, UINT stride) {
    DWORD on = begin2D(d); HRESULT r = oDPUP(d, t, n, v, stride); if (on) end2D(d, on); return r;
}
void scaleHookDevice(IDirect3DDevice9* d) {
    gProgs = 0;                                       // they belong to the device
    hookSlot(d, 37, (void*)HSetRT, (void**)&oSetRT);
    hookSlot(d, 43, (void*)HClear, (void**)&oClear);
    hookSlot(d, 47, (void*)HSetVP, (void**)&oSetVP);
    hookSlot(d, 48, (void*)HGetVP, (void**)&oGetVP);
    hookSlot(d, 81, (void*)HDP, (void**)&oDP);
    hookSlot(d, 82, (void*)HDIP, (void**)&oDIP);
    hookSlot(d, 83, (void*)HDPUP, (void**)&oDPUP);
}
void scaleDeviceReady(UINT w, UINT h) {
    gScaled = (int)w == gMode.w && (int)h == gMode.h && (w != (UINT)gMode.lw || h != (UINT)gMode.lh);
    gOnBack = true;
    fullViewport();
}
