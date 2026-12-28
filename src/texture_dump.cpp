#include "texture_dump.h"
#include "texture_pack.h"
#include "hook.h"
#include <d3d9.h>
#include <deque>
#include <string>
#include <unordered_set>
#include <vector>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char gDump[MAX_PATH];                          // empty = no such folder, nothing to do

// ---- saving a texture ----
// The archives (.ork) keep only 8-byte hashes of the file names, and the name is a part of the key a file is encrypted with
// (0x783100), so there is no list to go through. If xmlmod\textures_dump exists, a texture is saved when the game loads it, and
// the rest is looked for by names, see below.
// GTEX00: +6 D3DFORMAT, +0xa levels, +0xe D3DXIMAGE_INFO, from +0x2a the levels: width, height, size (DXT) or pitch, data.
// The game wrote DXT levels lower than 4 rows with size 0, the DDS ends before them.
#pragma pack(push, 1)
struct Gtex { char magic[6]; DWORD format; int levels; DWORD info[7]; };
struct Level { DWORD w, h, size; };
struct Dds { DWORD magic, size, flags, h, w, pitch, depth, levels, reserved[11], pfSize, pfFlags, fourCC, bits, r, g, b, a, caps, caps2[4]; };
#pragma pack(pop)
static_assert(sizeof(Gtex) == 0x2a && sizeof(Dds) == 128, "file headers");
static bool isDxt(DWORD f) { return f == D3DFMT_DXT1 || f == D3DFMT_DXT2 || f == D3DFMT_DXT3 || f == D3DFMT_DXT4 || f == D3DFMT_DXT5; }
static bool pixelFormat(Dds& d, DWORD f) {
    enum { RED8 = 0xff << 16 };                                                            // written out it looks like an address without at()
    static const struct { DWORD f, bits, r, g, b, a; } k[] = {
        { D3DFMT_A8R8G8B8, 32, RED8, 0xff00, 0xff, 0xff000000 }, { D3DFMT_X8R8G8B8, 32, RED8, 0xff00, 0xff, 0 },
        { D3DFMT_R8G8B8, 24, RED8, 0xff00, 0xff, 0 }, { D3DFMT_R5G6B5, 16, 0xf800, 0x7e0, 0x1f, 0 },
        { D3DFMT_X1R5G5B5, 16, 0x7c00, 0x3e0, 0x1f, 0 }, { D3DFMT_A1R5G5B5, 16, 0x7c00, 0x3e0, 0x1f, 0x8000 },
        { D3DFMT_A4R4G4B4, 16, 0xf00, 0xf0, 0xf, 0xf000 } };
    d.pfSize = 32;
    if (isDxt(f)) { d.pfFlags = 4; d.fourCC = f; return true; }                           // DDPF_FOURCC
    for (int i = 0; i < sizeof k / sizeof *k; i++) if (k[i].f == f) {
        d.pfFlags = k[i].a ? 0x41 : 0x40;                                                  // DDPF_RGB, DDPF_ALPHAPIXELS
        d.bits = k[i].bits; d.r = k[i].r; d.g = k[i].g; d.b = k[i].b; d.a = k[i].a;
        return true;
    }
    return false;
}
// the DDS of a GTEX, 0 = damaged or an unknown format
static char* toDds(const char* data, DWORD size, DWORD* outSize) {
    const Gtex* g = (const Gtex*)data;
    Dds d; memset(&d, 0, sizeof d);
    if (size < sizeof(Gtex) || !pixelFormat(d, g->format)) return 0;
    bool dxt = isDxt(g->format);
    char* out = (char*)malloc(sizeof d + size);                                            // never longer than the levels in the file
    if (!out) return 0;
    DWORD at = sizeof(Gtex), n = sizeof d;
    for (int i = 0; i < g->levels && size - at >= sizeof(Level); i++) {
        const Level* l = (const Level*)(data + at); at += sizeof(Level);
        if (l->w > 16384 || l->h > 16384 || l->size > 0x10000000) break;
        DWORD row = dxt ? (l->w + 3) / 4 * (g->format == D3DFMT_DXT1 ? 8 : 16) : l->w * d.bits / 8, rows = dxt ? (l->h + 3) / 4 : l->h;
        unsigned long long have = dxt ? l->size : (unsigned long long)l->size * l->h;
        if (!row || !rows || have > size - at || have < (unsigned long long)row * rows) break;
        DWORD pitch = dxt ? row : l->size;
        for (DWORD y = 0; y < rows; y++) memcpy(out + n + y * row, data + at + y * pitch, row);
        n += row * rows; at += (DWORD)have;
        if (!d.levels++) { d.w = l->w; d.h = l->h; d.pitch = dxt ? row * rows : row; }
    }
    if (!d.levels) { free(out); return 0; }
    d.magic = 0x20534444; d.size = 124;
    d.flags = 0x1007 | (dxt ? 0x80000 : 8) | (d.levels > 1 ? 0x20000 : 0);                 // caps, size, format; linear size / pitch; levels
    d.caps = 0x1000 | (d.levels > 1 ? 0x400008 : 0);
    memcpy(out, &d, sizeof d);
    *outSize = n;
    return out;
}
static void saveTexture(const char* path, const char* data, DWORD size) {
    bool gtex = size >= 6 && !memcmp(data, "GTEX00", 6);
    const char* ext = gtex || (size > 4 && !memcmp(data, "DDS ", 4)) ? "dds" : size > 4 && !memcmp(data, "\x89PNG", 4) ? "png" : size > 2 && !memcmp(data, "BM", 2) ? "bmp" : "tga";
    char name[MAX_PATH * 2];
    if (!textureFileName(name, gDump, path, ext) || GetFileAttributesA(name) != INVALID_FILE_ATTRIBUTES) return;
    DWORD n = size; char* dds = gtex ? toDds(data, size, &n) : 0;
    if (gtex && !dds) { logLine("texture not saved, format 0x%x: %s", size >= sizeof(Gtex) ? ((const Gtex*)data)->format : 0, path); return; }
    for (char* s = name + strlen(gDump) + 1; *s; s++) if (*s == '\\' || *s == '/') { char c = *s; *s = 0; CreateDirectoryA(name, 0); *s = c; }
    HANDLE f = CreateFileA(name, GENERIC_WRITE, 0, 0, CREATE_NEW, 0, 0);
    DWORD done = 0; bool ok = f != INVALID_HANDLE_VALUE && WriteFile(f, dds ? dds : data, n, &done, 0) && done == n;
    if (!ok) logLine("texture not saved, error %u: %s", GetLastError(), name);
    if (f != INVALID_HANDLE_VALUE) { CloseHandle(f); if (!ok) DeleteFileA(name); }
    free(dds);
}
// 0x80ffa0(this, data, size, levels), the call in 0x811440
static int __fastcall HCreate(char* t, void*, const char* data, DWORD size, int levels) {
    if (data && size) saveTexture(texturePath(*(const char**)(t + 0x5c)), data, size);
    return ((int (__fastcall*)(char*, void*, const char*, DWORD, int))at(0x80ffa0))(t, 0, data, size, levels);
}


// ---- going through the archives ----
// The archive object *0xecb9ec: slot 1 = is there such a file, slot 2 = open. +0x1c is the hash
// table of all files. The hash (0x4fce90) is of the path in lower case, for .gtex, .tga and .bmp
// without the extension. Asking costs next to nothing, so every word is tried in every folder known so far.
// Words come from the strings of the exe and from the contents of the files found with them: models name their textures, data
// files the models, and so on. A name with a number stands for its neighbours too: the engine makes such series itself.
// This finds 85% of the files in about a minute of the main menu, 12 ms per frame; the rest are names that are not written anywhere.
struct File { int unknown; char* data; int size, refs; };
struct Key { unsigned a, b; };
typedef std::string Str;
struct Folder { Str name; Key key; };
enum State { START, WORK, DONE };
static State gState;
static std::unordered_set<Str> gWordsSeen, gFoldersSeen, gFound;
static std::vector<Str> gWords; static std::vector<Folder> gFolders;
static std::deque<Str> gQueue;                        // found, not read yet
static size_t gNextWord, gNextFolder;                 // words x folders below these are done
static size_t gInWord, gInFolder;
static int gTextures;

static char* archive() { return *(char**)at(0xecb9ec); }
static Key hashOn(Key k, unsigned pos, const char* s, size_t n) {
    const int* mix = (const int*)at(0x9b1c98);
    for (size_t i = 0; i < n; i++) {
        int c = s[i]; if (c >= 'A' && c <= 'Z') c += 32;
        k.a = k.a * 31 + c; k.b = (k.b ^ (unsigned)(pos + i + 1)) * 3 + mix[c] + c;
    }
    return k;
}
static const Key kEmpty = { 0, 0xa4d6cf31 };
// a copy of the game's table that is quicker to ask: a and b of every file, open addressing
enum { SLOTS = 1 << 17 };
static Key gKeys[SLOTS]; static int gFiles;
static bool isEmpty(const Key& k) { return !k.a && !k.b; }
static void copyKeys() {
    struct Node { Key key; int value[7]; unsigned hash; Node* next; };
    struct Table { Node** buckets; int grow, size, allocated, count; };
    const Table* t = (const Table*)(archive() + 0x1c);
    for (int i = 0; i < t->size; i++) for (const Node* n = t->buckets[i]; n && gFiles < SLOTS / 2; n = n->next) {
        unsigned s = n->key.b % SLOTS; while (!isEmpty(gKeys[s])) s = (s + 1) % SLOTS;
        gKeys[s] = n->key; gFiles++;
    }
}
static bool known(const Key& k) {
    for (unsigned s = k.b % SLOTS; !isEmpty(gKeys[s]); s = (s + 1) % SLOTS) if (gKeys[s].a == k.a && gKeys[s].b == k.b) return true;
    return false;
}

static bool isTextureExt(const char* e) { return !_stricmp(e, ".gtex") || !_stricmp(e, ".tga") || !_stricmp(e, ".bmp"); }
static void addFolder(const Str& s) { if (gFoldersSeen.insert(s).second) { Folder f = { s, hashOn(kEmpty, 0, s.data(), s.size()) }; gFolders.push_back(f); } }
static void addWord(const Str& s) { if (s.size() >= 2 && s.size() < 128 && gWordsSeen.insert(s).second) gWords.push_back(s); }
// a name as it is written somewhere: with or without folders and the extension
static void addName(const char* p, size_t n) {
    Str s(p, n);
    for (size_t i = 0; i < s.size(); i++) s[i] = s[i] == '/' ? '\\' : (char)tolower((unsigned char)s[i]);
    while (!s.empty() && (s[0] == ' ' || s[0] == '\\' || (s[0] == '.' && s.size() > 1 && s[1] == '\\'))) s.erase(0, 1);
    while (!s.empty() && (s[s.size() - 1] == ' ' || s[s.size() - 1] == '.')) s.erase(s.size() - 1);
    size_t cut = s.rfind('\\');
    if (cut != Str::npos && cut + 1 == s.size()) return;
    size_t dot = s.rfind('.');
    if (dot != Str::npos && dot > 0 && isTextureExt(s.c_str() + dot)) s.erase(dot);
    addWord(s);
    while ((cut = s.find('\\')) != Str::npos) { s.erase(0, cut + 1); addWord(s); }
}
static bool nameChar(unsigned char c) { return isalnum(c) || (c && strchr("_-\\/. !()&'+#", c)); }
static void addText(const char* p, size_t n) {
    for (size_t i = 0; i < n;) {
        if (!nameChar(p[i])) { i++; continue; }
        size_t e = i; while (e < n && nameChar(p[e])) e++;
        if (e - i >= 3 && e - i < 4096) {
            if (e - i < 128) { addName(p + i, e - i); addName(p + i + 1, e - i - 1); }      // binary files: a length byte may look like a letter
            for (size_t a = i; a < e;) {                                                    // the same by words
                size_t b = a; while (b < e && p[b] != ' ') b++;
                if (b - a >= 3 && b - a < 128 && (a != i || b != e)) addName(p + a, b - a);
                a = b + 1;
            }
        }
        i = e;
    }
}
static void neighbours(const Str& s) {
    size_t e = s.rfind('.'); if (e == Str::npos || s.find('\\', e) != Str::npos) e = s.size();
    while (e && !isdigit((unsigned char)s[e - 1])) e--;
    size_t b = e; while (b && isdigit((unsigned char)s[b - 1]) && e - b < 5) b--;
    if (b == e) return;
    int v = atoi(s.substr(b, e - b).c_str());
    for (int d = -2; d <= 2; d++) if (d && v + d >= 0) {
        char t[16]; _snprintf(t, sizeof t, "%0*d", (int)(e - b), v + d);
        addWord(s.substr(0, b) + t + s.substr(e));
    }
}
static void tryIn(size_t folder, size_t word) {
    static const struct { const char* s; size_t n; } kTail[] = { { "", 0 }, { ".gobj", 5 }, { ".xml", 4 }, { ".txt", 4 }, { ".bin", 4 } };
    const Folder& f = gFolders[folder]; const Str& w = gWords[word];
    Key k = hashOn(f.key, (unsigned)f.name.size(), w.data(), w.size());
    unsigned pos = (unsigned)(f.name.size() + w.size()), hits = known(k);
    if (!memchr(w.data(), '.', w.size()))
        for (int i = 1; i < sizeof kTail / sizeof *kTail; i++) if (known(hashOn(k, pos, kTail[i].s, kTail[i].n))) hits |= 1 << i;
    if (!hits) return;
    Str name = w, base = f.name + w;                                                       // the lists grow below, the references die
    for (int i = 0; i < sizeof kTail / sizeof *kTail; i++) {
        Str full = base + kTail[i].s;
        if (!(hits >> i & 1) || !gFound.insert(full).second) continue;
        gQueue.push_back(full);
        size_t cut = full.rfind('\\'); if (cut != Str::npos) addFolder(full.substr(0, cut + 1));
        neighbours(name);
    }
}
static void readFound(const Str& path) {
    const char* dot = strrchr(path.c_str(), '.');
    static const char* const kMedia[] = { ".ogg", ".wav", ".mp3", ".avi", ".divx", ".ttf" };
    for (int i = 0; dot && i < sizeof kMedia / sizeof *kMedia; i++) if (!strcmp(dot, kMedia[i])) return;
    Str ask = path; if (!dot || strchr(dot, '\\')) ask += ".tga";                          // open() cuts it off again
    char* a = archive();
    File* f = ((File* (__fastcall*)(void*, void*, const char*))(*(void***)a)[2])(a, 0, ask.c_str());
    if (!f) return;
    if (f->data && f->size > 0) {
        bool tex = f->size > 6 && !memcmp(f->data, "GTEX00", 6);
        if (tex || ask.size() != path.size()) { saveTexture(ask.c_str(), f->data, f->size); gTextures++; }
        else addText(f->data, f->size);
    }
    if (--f->refs < 1) { ((void (__cdecl*)(void*, int))at(0x7e61d0))(f->data, 1); f->data = 0; f->size = 0; }   // as 0x811440 does
}
// the folders the engine puts before names are strings of their own in the exe; more are added where a file is found
static void addFolders(const char* p, size_t n) {
    for (size_t i = 0; i < n;) {
        size_t e = i; while (e < n && nameChar(p[e])) e++;
        if (e < n && !p[e] && e - i >= 4 && e - i < 128 && p[e - 1] == '\\' && p[i] != '\\' && (!i || !p[i - 1])) {
            Str s(p + i, e - i); for (size_t c = 0; c < s.size(); c++) s[c] = (char)tolower((unsigned char)s[c]);
            addFolder(s);
        }
        i = e + 1;
    }
}
static void start() {
    char* base = (char*)GetModuleHandleA(0);
    IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
    IMAGE_SECTION_HEADER* s = IMAGE_FIRST_SECTION(nt);
    copyKeys();
    addFolder("");
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++)
        if (!(s[i].Characteristics & IMAGE_SCN_CNT_CODE) && s[i].SizeOfRawData) {
            const char* p = base + s[i].VirtualAddress; size_t n = min(s[i].SizeOfRawData, s[i].Misc.VirtualSize);
            addFolders(p, n); addText(p, n);
        }
}
// done.txt says that everything was gone through: next time only what the game loads itself is looked at
static void doneName(char (&name)[MAX_PATH + 16]) { _snprintf(name, sizeof name, "%s\\done.txt", gDump); }
static void finish() {
    gState = DONE;
    char name[MAX_PATH + 16]; doneName(name);
    if (FILE* f = fopen(name, "w")) {
        fprintf(f, "Textures: %d. Files in the archives: %d, names found: %u.\nDelete this file to search again.\n", gTextures, gFiles, (unsigned)gFound.size());
        fclose(f);
    }
    gWordsSeen.clear(); gFoldersSeen.clear(); gFound.clear();
    std::vector<Str>().swap(gWords); std::vector<Folder>().swap(gFolders);
}
// every word below gNextWord was tried in every folder below gNextFolder; one new column or row at a time
static bool step() {
    if (!gQueue.empty()) { Str s = gQueue.front(); gQueue.pop_front(); readFound(s); return true; }
    if (gNextWord < gWords.size() && (gInFolder || !gInWord)) {
        if (gInFolder < gNextFolder) for (int i = 0; i < 256 && gInFolder < gNextFolder; i++) tryIn(gInFolder++, gNextWord);
        if (gInFolder >= gNextFolder) { gInFolder = 0; gNextWord++; }
        return true;
    }
    if (gNextFolder < gFolders.size()) {
        for (int i = 0; i < 256 && gInWord < gNextWord; i++) tryIn(gNextFolder, gInWord++);
        if (gInWord >= gNextWord) { gInWord = 0; gNextFolder++; }
        return true;
    }
    return false;
}
void textureDumpTick() {
    if (!*gDump || gState == DONE || !archive()) return;
    if (gState == START) { start(); gState = WORK; }
    LARGE_INTEGER q, a, b; QueryPerformanceFrequency(&q); QueryPerformanceCounter(&a);
    do {
        if (!step()) {
            finish();
            return;
        }
        QueryPerformanceCounter(&b);
    } while ((b.QuadPart - a.QuadPart) * 1000 < q.QuadPart * 12);
}
void installTextureDump(const char* folder) {
    strncpy(gDump, folder, sizeof gDump - 1);
    char name[MAX_PATH + 16]; doneName(name);
    if (GetFileAttributesA(name) != INVALID_FILE_ATTRIBUTES) gState = DONE;
    redirectCall(at(0x811491), at(0x80ffa0), (void*)HCreate);
}
