// The D3D part of the interface scale on a real device: 2D quads (user memory and vertex buffer), viewport, Clear, and a
// texture as render target. The screen is read back and compared with the scaled rectangles.
#include "../src/gui_scale.h"
#include "../src/resolution.h"
#include <stdio.h>
#pragma comment(lib, "d3d9.lib")

struct V { float x, y, z, w; DWORD c, s; float u, v; };
static const DWORD kFvf = D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX1;
static IDirect3DDevice9* d;
static void quad(V* q, float l, float t, float r, float b, DWORD c) {              // like 0x80a710
    V v[4] = { { l - .5f, t - .5f, 0, 1, c, 0, 0, 0 }, { r - .5f, t - .5f, 0, 1, c, 0, 1, 0 }, { r - .5f, b - .5f, 0, 1, c, 0, 1, 1 }, { l - .5f, b - .5f, 0, 1, c, 0, 0, 1 } };
    memcpy(q, v, sizeof v);
}
static int bad;
static void check(const char* what, IDirect3DSurface9* rt, int l, int t, int r, int b, DWORD in) {
    D3DSURFACE_DESC sd; rt->GetDesc(&sd);
    IDirect3DSurface9* m; d->CreateOffscreenPlainSurface(sd.Width, sd.Height, sd.Format, D3DPOOL_SYSTEMMEM, &m, 0);
    d->GetRenderTargetData(rt, m);
    D3DLOCKED_RECT lr; m->LockRect(&lr, 0, D3DLOCK_READONLY);
    int wrong = 0, x0 = 9999, y0 = 9999, x1 = -1, y1 = -1;
    for (int y = 0; y < (int)sd.Height; y++) for (int x = 0; x < (int)sd.Width; x++) {
        bool on = (((DWORD*)((char*)lr.pBits + y * lr.Pitch))[x] & 0xffffff) == (in & 0xffffff);
        if (on) { if (x < x0) x0 = x; if (y < y0) y0 = y; if (x + 1 > x1) x1 = x + 1; if (y + 1 > y1) y1 = y + 1; }
        wrong += on != (x >= l && x < r && y >= t && y < b);
    }
    m->UnlockRect(); m->Release();
    if (wrong) { bad++; printf("test_gui_scale: %s: want %d %d %d %d, got %d %d %d %d, %d pixels differ\n", what, l, t, r, b, x0, y0, x1, y1, wrong); }
}
int main() {
    Mode m = { 600, 450, 400, 300 }; gMode = m;                                     // 150%
    HWND h = CreateWindowA("STATIC", "", WS_POPUP, 0, 0, 600, 450, 0, 0, 0, 0);
    IDirect3D9* d3d = Direct3DCreate9(D3D_SDK_VERSION);
    D3DPRESENT_PARAMETERS pp = {}; pp.BackBufferWidth = 600; pp.BackBufferHeight = 450; pp.BackBufferFormat = D3DFMT_X8R8G8B8; pp.Windowed = TRUE; pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
    if (!d3d || FAILED(d3d->CreateDevice(0, D3DDEVTYPE_HAL, h, D3DCREATE_HARDWARE_VERTEXPROCESSING, &pp, &d))) { printf("test_gui_scale: no device, SKIPPED\n"); return 0; }
    scaleHookDevice(d); scaleDeviceReady(600, 450);
    IDirect3DSurface9* back; d->GetRenderTarget(0, &back);
    d->SetRenderState(D3DRS_LIGHTING, FALSE); d->SetRenderState(D3DRS_ZENABLE, FALSE);
    d->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);
    V q[4]; const DWORD red = 0xffff0000;
    d->BeginScene();
    // a quad in user memory
    d->Clear(0, 0, D3DCLEAR_TARGET, 0, 1, 0); quad(q, 20, 40, 100, 80, red);
    d->SetFVF(kFvf); d->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, q, sizeof(V)); check("quad", back, 30, 60, 150, 120, red);
    // from a vertex buffer, cut by a viewport
    IDirect3DVertexBuffer9* vb; void* p; d->CreateVertexBuffer(sizeof q, D3DUSAGE_WRITEONLY, kFvf, D3DPOOL_MANAGED, &vb, 0);
    vb->Lock(0, 0, &p, 0); memcpy(p, q, sizeof q); vb->Unlock();
    D3DVIEWPORT9 vp = { 40, 50, 200, 100, 0, 1 }, got; d->Clear(0, 0, D3DCLEAR_TARGET, 0, 1, 0); d->SetViewport(&vp); d->GetViewport(&got);
    if (memcmp(&vp, &got, sizeof vp)) { bad++; printf("test_gui_scale: GetViewport differs\n"); }
    d->SetStreamSource(0, vb, 0, sizeof(V)); d->SetFVF(kFvf); d->DrawPrimitive(D3DPT_TRIANGLEFAN, 0, 2); check("vertex buffer, viewport", back, 60, 75, 150, 120, red);
    // Clear of a rectangle
    D3DVIEWPORT9 all = { 0, 0, 400, 300, 0, 1 }; d->SetViewport(&all); d->Clear(0, 0, D3DCLEAR_TARGET, 0, 1, 0);
    D3DRECT rc = { 10, 20, 30, 40 }; d->Clear(1, &rc, D3DCLEAR_TARGET, red, 1, 0); check("Clear", back, 15, 30, 45, 60, red);
    // another render target is not scaled, going back restores the scale
    IDirect3DTexture9* tex; IDirect3DSurface9* ts; d->CreateTexture(256, 256, 1, D3DUSAGE_RENDERTARGET, D3DFMT_X8R8G8B8, D3DPOOL_DEFAULT, &tex, 0); tex->GetSurfaceLevel(0, &ts);
    d->SetRenderTarget(0, ts); d->Clear(0, 0, D3DCLEAR_TARGET, 0, 1, 0); d->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, q, sizeof(V)); check("texture", ts, 20, 40, 100, 80, red);
    d->SetRenderTarget(0, back); d->Clear(0, 0, D3DCLEAR_TARGET, 0, 1, 0); d->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, q, sizeof(V)); check("back again", back, 30, 60, 150, 120, red);
    d->EndScene();
    printf("test_gui_scale: %s\n", bad ? "FAILED" : "OK");
    return bad != 0;
}
