#include "layout_template.h"
#include "labels.h"
#include "language.h"
#include "monitor.h"
#include "resolution.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// xmlmod\layouts\<path> is the game file with every size-dependent number written as an expression in {...}
// (built by tools\make_layouts.py; tests\test_templates.py compares both evaluators): W, H = screen size, integers, + - * / (floor division), unary -, ( ), max(a,b),
// min(a,b); {f:...} = float arithmetic printed with 6 decimals; {RES}, {SCALES}, {MONITORS}, {LANGUAGES} = the lists for the Options combos;
// {T:...} = a label of the mod in the language of the game, by its English text (labels.inc);
// {ALL} (leading) = the template also applies at 1280x1024, otherwise only to wider modes. The result is written
// into the game's own file buffer, so it must not be longer than the original file.
static unsigned pathHash(const char* s) {
    unsigned h = 2166136261u;
    for (; *s; s++) { unsigned char c = (unsigned char)*s; if (c == '/') c = '\\'; else if (c >= 'A' && c <= 'Z') c += 32; h ^= c; h *= 16777619u; }
    return h ? h : 1;
}
#define NTPL 1024                                       // open-addressing table of the files in xmlmod\layouts
static Tpl gTpl[NTPL]; static int gTplN; static bool gTplScanned;
static Tpl* tplSlot(unsigned h, bool add) {
    for (unsigned i = h; ; i++) {
        Tpl* t = &gTpl[i & (NTPL - 1)];
        if (t->h == h) return t;
        if (!t->h) { if (!add || gTplN >= NTPL / 2) return 0; t->h = h; gTplN++; return t; }
    }
}
static void tplScan(char* dir, size_t base) {                      // dir: MAX_PATH buffer, base = length of the root prefix
    size_t n = strlen(dir);
    if (n + 3 >= MAX_PATH) return;
    strcpy(dir + n, "\\*");
    WIN32_FIND_DATAA fd; HANDLE fh = FindFirstFileA(dir, &fd);
    dir[n] = 0;
    if (fh == INVALID_HANDLE_VALUE) return;
    do {
        if (fd.cFileName[0] == '.' && (!fd.cFileName[1] || (fd.cFileName[1] == '.' && !fd.cFileName[2]))) continue;
        if (n + 1 + strlen(fd.cFileName) >= MAX_PATH) continue;
        dir[n] = '\\'; strcpy(dir + n + 1, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) tplScan(dir, base); else tplSlot(pathHash(dir + base), true);
        dir[n] = 0;
    } while (FindNextFileA(fh, &fd));
    FindClose(fh);
}
char gLayoutRoot[MAX_PATH];
static void findLayoutRoot() {
    if (gLayoutRoot[0]) return;
    char exe[MAX_PATH]; GetModuleFileNameA(NULL, exe, MAX_PATH); exe[MAX_PATH - 1] = 0;
    char* s = strrchr(exe, '\\'); if (s) *s = 0;
    _snprintf(gLayoutRoot, sizeof gLayoutRoot, "%s\\xmlmod\\layouts", exe); gLayoutRoot[MAX_PATH - 1] = 0;
}
Tpl* getTemplate(const char* path) {
    if (!gTplScanned) { findLayoutRoot(); char d[MAX_PATH]; strcpy(d, gLayoutRoot); tplScan(d, strlen(d) + 1); gTplScanned = true; }
    Tpl* t = tplSlot(pathHash(path), false);
    if (!t) return 0;
    if (!t->loaded) {
        t->loaded = true;
        char p[MAX_PATH]; _snprintf(p, sizeof p, "%s\\%s", gLayoutRoot, path); p[MAX_PATH - 1] = 0;
        FILE* f = fopen(p, "rb");
        if (f) {
            fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
            if (n > 0 && n < (16 << 20) && (t->text = (char*)malloc(n + 1)) != 0) {
                t->len = (int)fread(t->text, 1, n, f); t->text[t->len] = 0;
                t->all = strncmp(t->text, "{ALL}", 5) == 0;
            }
            fclose(f);
        }
    }
    return t->text ? t : 0;
}
struct EP { const char* s; double W, H; bool fl, err; };
static double epExpr(EP* p);
static void epWs(EP* p) { while (*p->s == ' ') p->s++; }
static bool epEat(EP* p, char c) { epWs(p); if (*p->s == c) { p->s++; return true; } p->err = true; return false; }
static double epPrim(EP* p) {
    epWs(p);
    const char* s = p->s;
    if (*s == '(') { p->s++; double v = epExpr(p); epEat(p, ')'); return v; }
    if (*s == '-') { p->s++; return -epPrim(p); }
    if (*s == 'W') { p->s++; return p->W; }
    if (*s == 'H') { p->s++; return p->H; }
    if ((s[0] == 'm' && s[1] == 'a' && s[2] == 'x' && s[3] == '(') || (s[0] == 'm' && s[1] == 'i' && s[2] == 'n' && s[3] == '(')) {
        bool mx = s[1] == 'a'; p->s += 4;
        double a = epExpr(p); epEat(p, ',');
        double b = epExpr(p); epEat(p, ')');
        return mx ? (a > b ? a : b) : (a < b ? a : b);
    }
    if ((*s >= '0' && *s <= '9') || *s == '.') { char* e; double v = strtod(s, &e); p->s = e; return v; }
    p->err = true; return 0;
}
static double epTerm(EP* p) {
    double v = epPrim(p);
    for (;;) {
        epWs(p);
        if (*p->s == '*') { p->s++; v *= epPrim(p); }
        else if (*p->s == '/') { p->s++; double d = epPrim(p); if (d == 0) { p->err = true; return 0; } v = p->fl ? v / d : floor(v / d); }
        else return v;
    }
}
static double epExpr(EP* p) {
    double v = epTerm(p);
    for (;;) {
        epWs(p);
        if (*p->s == '+') { p->s++; v += epTerm(p); }
        else if (*p->s == '-') { p->s++; v -= epTerm(p); }
        else return v;
    }
}
int evalTemplate(const Tpl* t, char* out, unsigned cap, int W, int H) {
    unsigned n = 0;
    const char* s = t->text; const char* end = s + t->len;
    if (t->all) s += 5;
    while (s < end) {
        const char* b = (const char*)memchr(s, '{', end - s);
        unsigned lit = (unsigned)((b ? b : end) - s);
        if (n + lit > cap) return -1;
        memcpy(out + n, s, lit); n += lit;
        if (!b) break;
        const char* e = (const char*)memchr(b, '}', end - b);
        if (!e || e - b > 200) return -1;
        char ex[208]; memcpy(ex, b + 1, e - b - 1); ex[e - b - 1] = 0;
        char val[512]; int k;
        if (strcmp(ex, "RES") == 0) k = resList(val, sizeof val);
        else if (strcmp(ex, "SCALES") == 0) k = scaleList(val, sizeof val);
        else if (strcmp(ex, "MONITORS") == 0) k = monitorList(val, sizeof val);
        else if (strcmp(ex, "LANGUAGES") == 0) k = languageList(val, sizeof val);
        else if (ex[0] == 'T' && ex[1] == ':') { const char* s = label(ex + 2, textLanguage()); k = (int)strlen(s); if (k >= (int)sizeof val) return -1; memcpy(val, s, k); }
        else {
            EP p = { ex, (double)W, (double)H, false, false };
            if (ex[0] == 'f' && ex[1] == ':') { p.s += 2; p.fl = true; }
            double v = epExpr(&p); epWs(&p);
            if (p.err || *p.s) return -1;
            k = p.fl ? sprintf(val, "%.6f", v) : sprintf(val, "%d", (int)floor(v + 0.5));
        }
        if (n + k > cap) return -1;
        memcpy(out + n, val, k); n += k;
        s = e + 1;
    }
    return (int)n;
}
