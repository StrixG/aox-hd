#include "language.h"
#include "cvars.h"
#include "early_setting.h"
#include "hook.h"
#include <stdio.h>
#include <string.h>

// ---- choice of the language ----
// The start-up code 0x563550 takes a Windows language id from the registry (HKCU, then HKLM of the game, "Language") and looks it
// up with 0x7ef360 in the table of languages; the result at 0xac97e0 decides everything else: the texts
// Localization\<part>\<name> {<id>}.xml, the fonts (0x461270), the archives Data.<locale>.ork (0x782d30), and the folder
// ".<name> {<id>}\" in which a sound is looked for first (0x4ebb80). We only give another id to that look-up.
// Archives of all editions hold texts of ten languages; voices came separately, without them the installed ones are heard.
// The cvar is the item of the combo in Options: 0 = as installed, then the languages found in the archives, in the order
// below. The game needs the language before it reads Config.con, so it is also kept in the registry, for each edition apart.
struct Language { int id; const char* locale; const char* name; };
static const int kIds[] = { 0x409, 0x407, 0x40c, 0xc0a, 0x410, 0x415, 0x405, 0x40e, 0x419, 0x404, 0x804 };      // the game's own list, 0x4b62d0
static const int kAll = sizeof kIds / sizeof *kIds;
static EarlySetting gSaved = { "Language", -1 };
static const Language* gFound[kAll]; static int gFoundN = -1;

typedef const Language* (__cdecl *PFNFIND)(int id);                                       // an unknown id gives the first of the table
static const Language* find(int id) { return ((PFNFIND)at(0x7ef360))(id); }
static const Language* __cdecl HStartLanguage(int id) {
    const Language* l = gSaved.get() ? find(gSaved.get()) : 0;
    return l && l->id == gSaved.get() ? l : find(id);
}
static bool search() {                                                                     // false = the archives are not open yet
    if (gFoundN >= 0) return true;
    void* archive = *(void**)at(0xecb9ec);
    if (!archive) return false;
    gFoundN = 0;
    for (int i = 0; i < kAll; i++) {
        const Language* l = find(kIds[i]); char path[160];
        if (l->id != kIds[i]) continue;
        _snprintf(path, sizeof path, "Localization\\Master\\%s {%04x}.xml", l->name, l->id); path[sizeof path - 1] = 0;
        if (((bool (__fastcall*)(void*, void*, const char*))(*(void***)archive)[1])(archive, 0, path)) gFound[gFoundN++] = l;
    }
    return true;
}
int languageList(char* out, int cap) {
    int n = 0; *out = 0;
    for (int i = 0; cvarsReady() && search() && i < gFoundN; i++) {
        const char* name = gFound[i]->name; const char* end = strstr(name, " (");          // "German (Germany)", but both kinds of Chinese
        char b[64]; int k = _snprintf(b, sizeof b, "&#10;%.*s", end && (gFound[i]->id & 0x3ff) != 4 ? (int)(end - name) : (int)strlen(name), name);
        if (k < 0 || n + k >= cap) break;
        memcpy(out + n, b, k + 1); n += k;
    }
    return n;
}
int gTextLanguage;
int textLanguage() {
    const Language* l = gTextLanguage ? 0 : *(const Language**)at(0xac97e0);
    if (!l) return gTextLanguage;
    if (strcmp(gameId(), "ru14") == 0 || !search()) return l->id;
    for (int i = 0; i < gFoundN; i++) if (gFound[i] == l) return l->id;
    return 0x409;                                                                          // no such texts: the game shows English, and its fonts may lack the letters
}
void languageTick() {
    if (!cvarsReady() || !search()) return;
    int i = (int)(cvarValue(&gLanguage) + 0.5f);
    gSaved.set(i > 0 && i <= gFoundN ? gFound[i - 1]->id : 0);
}
void installLanguage() {
    static char name[32]; _snprintf(name, sizeof name - 1, "Language %s", gameId());
    gSaved.name = name;
    redirectCall(at(0x563a82), at(0x7ef360), (void*)HStartLanguage);
}
