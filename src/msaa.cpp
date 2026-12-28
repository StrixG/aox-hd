#include "msaa.h"
#include "cvars.h"
#include "display.h"
#include "gui_scale.h"
#include "hook.h"
#include "monitor.h"
#include "resolution.h"
#include <windows.h>
#include <d3d9.h>

// ---- the D3D device: real back-buffer size (interface scale), window or exclusive mode (display.cpp), and
// ---- anti-aliasing: gfx_AntiAliasing (Options > Video) -> MSAA on the back buffer ----
// Direct3DCreate9 (IAT 0x9b17b4) is wrapped; IDirect3D9::CreateDevice and IDirect3DDevice9::Reset get the
// sample count put into D3DPRESENT_PARAMETERS, CreateDepthStencilSurface of back-buffer size gets the same
// count so the game's own depth buffers still match. Takes effect at device creation / Reset (restart or
// resolution change). dgVoodoo must keep Antialiasing = appdriven.
// The game's parameters are never changed: it keeps them and derives the size of its GUI from them.
typedef IDirect3D9* (WINAPI *PFND3DC9)(UINT);
typedef HRESULT (STDMETHODCALLTYPE *PFNCREATEDEV)(IDirect3D9*, UINT, D3DDEVTYPE, HWND, DWORD, D3DPRESENT_PARAMETERS*, IDirect3DDevice9**);
typedef HRESULT (STDMETHODCALLTYPE *PFNRESET)(IDirect3DDevice9*, D3DPRESENT_PARAMETERS*);
typedef HRESULT (STDMETHODCALLTYPE *PFNCDS)(IDirect3DDevice9*, UINT, UINT, D3DFORMAT, D3DMULTISAMPLE_TYPE, DWORD, BOOL, IDirect3DSurface9**, HANDLE*);
static PFND3DC9 oD3DC9; static PFNCREATEDEV oCreateDev; static PFNRESET oReset; static PFNCDS oCDS;
static IDirect3D9* gD3D; static UINT gAdapter; static D3DDEVTYPE gDevType = D3DDEVTYPE_HAL;
static D3DMULTISAMPLE_TYPE gMS; static UINT gBBW, gBBH;
static int gAppliedBorderless = -1;                    // -1: the game itself asked for a window (start-up)
static int gAppliedLvl = -1;   // gfx_AntiAliasing level used at the last CreateDevice/Reset
typedef HRESULT (STDMETHODCALLTYPE *PFNTCL)(IDirect3DDevice9*);
static PFNTCL oTCL;
static int aaLevel() { if (!cvarsReady()) return 0; int l = (int)(cvarValue(&gAA) + 0.5f); return l < 0 ? 0 : l > 3 ? 3 : l; }
static D3DMULTISAMPLE_TYPE wantedMS(D3DPRESENT_PARAMETERS* pp) {
    int lvl = aaLevel(); gAppliedLvl = lvl;
    static const D3DMULTISAMPLE_TYPE kMS[] = { D3DMULTISAMPLE_NONE, D3DMULTISAMPLE_2_SAMPLES, D3DMULTISAMPLE_4_SAMPLES, D3DMULTISAMPLE_8_SAMPLES };
    for (; lvl > 0; lvl--) {   // fall back to the highest supported count
        DWORD q = 0;
        if (gD3D && SUCCEEDED(gD3D->CheckDeviceMultiSampleType(gAdapter, gDevType, pp->BackBufferFormat == D3DFMT_UNKNOWN ? D3DFMT_X8R8G8B8 : pp->BackBufferFormat,
                                                               pp->Windowed, kMS[lvl], &q))
            && (!pp->EnableAutoDepthStencil || SUCCEEDED(gD3D->CheckDeviceMultiSampleType(gAdapter, gDevType, pp->AutoDepthStencilFormat, pp->Windowed, kMS[lvl], &q))))
            return kMS[lvl];
    }
    return D3DMULTISAMPLE_NONE;
}
static void applyMode(D3DPRESENT_PARAMETERS* pp) {
    gAppliedBorderless = -1;
    if (pp->Windowed) return;
    if ((int)pp->BackBufferWidth == gMode.lw && (int)pp->BackBufferHeight == gMode.lh) { pp->BackBufferWidth = gMode.w; pp->BackBufferHeight = gMode.h; }
    gAppliedBorderless = wantBorderless();
    if (gAppliedBorderless) { pp->Windowed = TRUE; pp->FullScreen_RefreshRateInHz = 0; pp->SwapEffect = D3DSWAPEFFECT_DISCARD; }
}
static void applyAA(D3DPRESENT_PARAMETERS* pp) {
    D3DMULTISAMPLE_TYPE ms = wantedMS(pp);
    pp->MultiSampleType = ms; pp->MultiSampleQuality = 0;   // the game itself never asks for MSAA; the stored params are reused on Reset
    if (ms != D3DMULTISAMPLE_NONE) {
        pp->SwapEffect = D3DSWAPEFFECT_DISCARD;
        pp->Flags &= ~D3DPRESENTFLAG_LOCKABLE_BACKBUFFER;
    }
    gMS = pp->MultiSampleType; gBBW = pp->BackBufferWidth; gBBH = pp->BackBufferHeight;
}
static HRESULT STDMETHODCALLTYPE HCDS(IDirect3DDevice9* d, UINT w, UINT h, D3DFORMAT f, D3DMULTISAMPLE_TYPE ms, DWORD q, BOOL disc, IDirect3DSurface9** s, HANDLE* sh) {
    if ((int)w == gMode.lw && (int)h == gMode.lh && gBBW == (UINT)gMode.w && gBBH == (UINT)gMode.h) { w = gBBW; h = gBBH; }
    if (gMS != D3DMULTISAMPLE_NONE && ms == D3DMULTISAMPLE_NONE && (!gBBW || (w == gBBW && h == gBBH))) { ms = gMS; q = 0; }
    return oCDS(d, w, h, f, ms, q, disc, s, sh);
}
// the game polls TestCooperativeLevel every frame (0x80db40, from the render 0x6da95f) and on DEVICENOTRESET runs its own
// release -> Reset -> restore (0x80ca80); report that state once when the AA or window option changed, so it applies at once
static HRESULT STDMETHODCALLTYPE HTCL(IDirect3DDevice9* d) {
    HRESULT r = oTCL(d);
    if (r == D3D_OK && gAppliedLvl >= 0 && aaLevel() != gAppliedLvl) return D3DERR_DEVICENOTRESET;
    if (r == D3D_OK && gAppliedBorderless >= 0 && (int)wantBorderless() != gAppliedBorderless) return D3DERR_DEVICENOTRESET;
    return r;
}
static HRESULT STDMETHODCALLTYPE HReset(IDirect3DDevice9* d, D3DPRESENT_PARAMETERS* pp) {
    if (!pp) return oReset(d, pp);
    D3DPRESENT_PARAMETERS mine = *pp;
    applyMode(&mine);
    D3DPRESENT_PARAMETERS keep = mine;
    applyAA(&mine);
    HRESULT r = oReset(d, &mine);
    if (FAILED(r) && mine.MultiSampleType != keep.MultiSampleType) {        // never lose the device because of AA
        mine = keep; gMS = keep.MultiSampleType; r = oReset(d, &mine);
    }
    if (SUCCEEDED(r)) scaleDeviceReady(mine.BackBufferWidth, mine.BackBufferHeight);
    return r;
}
static HRESULT STDMETHODCALLTYPE HCreateDev(IDirect3D9* self, UINT ad, D3DDEVTYPE t, HWND w, DWORD fl, D3DPRESENT_PARAMETERS* pp, IDirect3DDevice9** out) {
    if (!ad && (ad = monitorForDevice(self)) != 0) {                                    // not on the chosen monitor = on the primary one
        HRESULT r = HCreateDev(self, ad, t, w, fl, pp, out);
        if (SUCCEEDED(r)) return r;
        logLine("no device on monitor %u: 0x%08x", ad + 1, (unsigned)r);
        ad = monitorPrimary();
    }
    gD3D = self; gAdapter = ad; gDevType = t;
    if (!pp) return oCreateDev(self, ad, t, w, fl, pp, out);
    D3DPRESENT_PARAMETERS mine = *pp;
    applyMode(&mine);
    D3DPRESENT_PARAMETERS keep = mine;
    applyAA(&mine);
    HRESULT r = oCreateDev(self, ad, t, w, fl, &mine, out);
    if (FAILED(r) && mine.MultiSampleType != keep.MultiSampleType) {
        mine = keep; gMS = keep.MultiSampleType; r = oCreateDev(self, ad, t, w, fl, &mine, out);
    }
    if (SUCCEEDED(r) && out && *out) {
        hookSlot(*out, 16, (void*)HReset, (void**)&oReset);
        hookSlot(*out, 29, (void*)HCDS, (void**)&oCDS);
        hookSlot(*out, 3, (void*)HTCL, (void**)&oTCL);
        scaleHookDevice(*out);
        scaleDeviceReady(mine.BackBufferWidth, mine.BackBufferHeight);
    }
    return r;
}
// the same list the game checks a full-screen mode against (0x8148c0); no list = no filter
static bool modeSupported(int w, int h) {
    UINT ad = monitorForModes(wantBorderless()), n = gD3D ? gD3D->GetAdapterModeCount(ad, D3DFMT_X8R8G8B8) : 0;
    for (UINT i = 0; i < n; i++) {
        D3DDISPLAYMODE m;
        if (SUCCEEDED(gD3D->EnumAdapterModes(ad, D3DFMT_X8R8G8B8, i, &m)) && (int)m.Width == w && (int)m.Height == h) return true;
    }
    return n == 0;
}
static IDirect3D9* WINAPI HD3DC9(UINT sdk) {
    IDirect3D9* d = oD3DC9(sdk);
    if (d) { gD3D = d; gModeSupported = modeSupported; hookSlot(d, 16, (void*)HCreateDev, (void**)&oCreateDev); }
    return d;
}
void installMsaa() {
    void** iat = (void**)at(0x9b17b4);
    if (IsBadReadPtr(iat, 4) || !*iat || *iat == (void*)HD3DC9) return;
    oD3DC9 = (PFND3DC9)*iat; void* nv = (void*)HD3DC9;
    patchBytes((unsigned)iat, 0, &nv, 4);
}
