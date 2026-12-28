#include "texture_pack.h"
#include "texture_dump.h"
#include "hook.h"
#include <d3d9.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// ---- replacement textures ----
// xmlmod\textures\<path of the game's texture>.dds / .png / .tga / .bmp is drawn in place of that texture, at any size.
// The path is the one in the archives (see HOpen), its extension is ignored: a .tga or .bmp is often a GTEX inside anyway.
// The engine's texture: +0xc IDirect3DTexture9, +0x10 D3DSURFACE_DESC (the real size), +0x30 D3DXIMAGE_INFO (the size the GUI
// counts in), +0x5c path. It is loaded when first needed: 0x811440 opens the file, 0x80ffa0 makes the D3D texture of it
// (GTEX00 = the game's own format, 0x80fa40; anything else goes to D3DX), 0x810da0 compresses it if gfx_CompressTextures is on.
// The minimap and the fonts read pixels back and the GUI counts in pixels, so the game keeps its own texture. Ours is
// hung on it as private data, lives as long as that, and takes its place only when the engine binds it: 0x80a680(stage,
// texture, frame), the only way to SetTexture for textures from files. (A hook of the device's SetTexture does not work:
// the runtime exchanges that vtable entry itself.)
static const GUID kGuid = { 0x2b7c1e54, 0x8d0f, 0x4c63, { 0xa1, 0x5e, 0x73, 0x09, 0xd4, 0x2f, 0xb8, 0x16 } };
struct Texture { char pad0[0xc]; IDirect3DTexture9* d3d; char pad10[0x5c - 0x10]; const char* path; };
static char gRoot[MAX_PATH];
static int gCount;                                    // textures replaced so far: none = nothing to look for

typedef HRESULT (WINAPI *PFNFROMMEMORY)(IDirect3DDevice9*, const void* data, UINT size, UINT w, UINT h, UINT mips, DWORD usage, D3DFORMAT, D3DPOOL,
                                        DWORD filter, DWORD mipFilter, D3DCOLOR key, void* info, PALETTEENTRY*, IDirect3DTexture9**);
static const PFNFROMMEMORY fromMemory = (PFNFROMMEMORY)at(0x87d123);                       // D3DXCreateTextureFromFileInMemoryEx
enum { DEFAULT_SIZE = -1, TRIANGLE = 4, BOX = 5 };                                         // D3DX_DEFAULT, D3DX_FILTER_*

static void* readFile(const char* name, DWORD* size) {
    HANDLE f = CreateFileA(name, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    if (f == INVALID_HANDLE_VALUE) return 0;
    DWORD n = GetFileSize(f, 0), got = 0;
    void* p = n && n != INVALID_FILE_SIZE ? malloc(n) : 0;
    if (p && (!ReadFile(f, p, n, &got, 0) || got != n)) { free(p); p = 0; }
    CloseHandle(f);
    *size = n;
    return p;
}
// <root>\<path of the texture without the extension>.<ext>
bool textureFileName(char (&name)[MAX_PATH * 2], const char* root, const char* path, const char* ext) {
    if (!path || !*path || strstr(path, "..") || strchr(path, ':')) return false;
    while (*path == '\\' || *path == '/') path++;
    const char* dot = strrchr(path, '.'); if (dot && strpbrk(dot, "\\/")) dot = 0;
    int n = _snprintf(name, sizeof name, "%s\\%.*s.%s", root, dot ? (int)(dot - path) : (int)strlen(path), path, ext);
    return n > 0 && n < (int)sizeof name;
}
static const char* const kExt[] = { "dds", "png", "tga", "bmp" };
static void attach(Texture* t, const char* path) {
    if (!t->d3d) return;
    char name[MAX_PATH * 2]; DWORD size = 0; void* data = 0;
    for (int i = 0; i < 4 && !data; i++) {
        if (!textureFileName(name, gRoot, path, kExt[i])) return;
        data = readFile(name, &size);
    }
    if (!data) return;
    IDirect3DDevice9* d = 0; IDirect3DTexture9* big = 0;
    HRESULT r = t->d3d->GetDevice(&d);
    if (SUCCEEDED(r)) {
        r = fromMemory(d, data, size, DEFAULT_SIZE, DEFAULT_SIZE, 0, 0, D3DFMT_UNKNOWN, D3DPOOL_MANAGED, TRIANGLE, BOX, 0, 0, 0, &big);
        d->Release();
    }
    free(data);
    if (SUCCEEDED(r) && big) {
        r = t->d3d->SetPrivateData(kGuid, big, sizeof(IUnknown*), D3DSPD_IUNKNOWN);        // takes a reference
        big->Release();
        if (SUCCEEDED(r)) gCount++;
    }
    if (FAILED(r)) logLine("texture not loaded (0x%08x): %s", (unsigned)r, name);
}

// The path of a texture says little: the engine asks for "hatso.bmp" and tries its folders (0xecb9ac and others like it). All of
// them end in the archive object *0xecb9ec, open(path) = slot 2, 0 = no such file: the last path found there is the full one.
typedef void* (__fastcall *PFNOPEN)(void*, void*, const char*);
static PFNOPEN oOpen;
static __declspec(thread) char gOpened[MAX_PATH];
static void* __fastcall HOpen(void* self, void*, const char* path) {
    void* f = oOpen(self, 0, path);
    if (f && path) { if (path[0] == '.' && path[1] == '\\') path += 2; strncpy(gOpened, path, sizeof gOpened - 1); }
    return f;
}
static void hookArchive() {
    void* a = *(void**)at(0xecb9ec);
    if (a && !oOpen) hookSlot(a, 2, (void*)HOpen, (void**)&oOpen);
}
const char* texturePath(const char* asked) { return *gOpened ? gOpened : asked; }

typedef int (__fastcall *PFNLOAD)(Texture*, void*);
static PFNLOAD oLoad;
static int __fastcall HLoad(Texture* t, void*) {
    hookArchive();
    gOpened[0] = 0;
    int r = oLoad(t, 0);
    if (r >= 0 && *gRoot) attach(t, texturePath(t->path));
    return r;
}
// 0x8119b0(this, frame): the D3D texture of a texture or of one of its frames
static IDirect3DTexture9* __fastcall HBind(Texture* t, void*, int frame) {
    IDirect3DTexture9* own = ((IDirect3DTexture9* (__fastcall*)(Texture*, void*, int))at(0x8119b0))(t, 0, frame);
    IDirect3DTexture9* big = 0; DWORD n = sizeof big;
    if (!own || !gCount || FAILED(own->GetPrivateData(kGuid, &big, &n))) return own;
    big->Release();                                                                        // the private data keeps it
    return big;
}
static bool findFolder(char (&path)[MAX_PATH], const char* exeDir, const char* name) {
    int n = _snprintf(path, sizeof path, "%s\\xmlmod\\%s", exeDir, name);
    DWORD a = n > 0 && n < (int)sizeof path ? GetFileAttributesA(path) : INVALID_FILE_ATTRIBUTES;
    if (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY)) return true;
    *path = 0;
    return false;
}
void installTexturePack() {
    char exe[MAX_PATH]; DWORD n = GetModuleFileNameA(0, exe, sizeof exe);
    char* s = n && n < sizeof exe ? strrchr(exe, '\\') : 0;
    if (!s) return;
    *s = 0;
    static const unsigned char pLoad[] = { 0x56, 0x57, 0x8b, 0xf9, 0x8b, 0x47, 0x5c };     // push esi; push edi; mov edi,ecx; mov eax,[edi+5ch]
    char dump[MAX_PATH];
    bool save = findFolder(dump, exe, "textures_dump"), use = findFolder(gRoot, exe, "textures");
    if (save) installTextureDump(dump);
    if (use && !redirectCall(at(0x80a6b2), at(0x8119b0), (void*)HBind)) { *gRoot = 0; use = false; }
    if (save || use) oLoad = (PFNLOAD)hookFn(at(0x811440), pLoad, sizeof pLoad, (void*)HLoad);
}
