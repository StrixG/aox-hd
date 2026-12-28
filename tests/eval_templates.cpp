// eval_templates <layouts folder> <out folder> <WxH@language id>...   reads template paths from stdin, writes <out>\<WxH@id>\<n>.txt
// and <out>\res.txt, scales.txt, monitors.txt (the {RES}, {SCALES} and {MONITORS} lists; {LANGUAGES} is empty without the game). Driven by test_templates.py.
#include "../src/language.h"
#include "../src/layout_template.h"
#include "../src/monitor.h"
#include "../src/resolution.h"
#include <stdio.h>
#include <string.h>

static bool save(const char* path, const char* data, int n) {
    FILE* f = fopen(path, "wb"); if (!f) return false;
    fwrite(data, 1, n, f); fclose(f); return true;
}
int main(int argc, char** argv) {
    static char buf[1 << 20]; char rel[MAX_PATH], p[MAX_PATH];
    if (argc < 4) return 2;
    strcpy(gLayoutRoot, argv[1]);
    ResHeight(0);                                   // adds the desktop mode to the table
    sprintf(p, "%s\\res.txt", argv[2]);
    if (!save(p, buf, resList(buf, sizeof buf))) return 2;
    sprintf(p, "%s\\scales.txt", argv[2]);
    if (!save(p, buf, scaleList(buf, sizeof buf))) return 2;
    sprintf(p, "%s\\monitors.txt", argv[2]);
    if (!save(p, buf, monitorList(buf, sizeof buf))) return 2;
    for (int k = 0; fgets(rel, sizeof rel, stdin); k++) {
        rel[strcspn(rel, "\r\n")] = 0;
        Tpl* t = getTemplate(rel);
        if (!t) { printf("no template: %s\n", rel); return 1; }
        for (int i = 3; i < argc; i++) {
            int W, H; if (sscanf(argv[i], "%dx%d@%x", &W, &H, &gTextLanguage) != 3) return 2;
            int n = evalTemplate(t, buf, sizeof buf, W, H);
            if (n < 0) { printf("eval failed: %s %s\n", rel, argv[i]); return 1; }
            sprintf(p, "%s\\%s\\%d.txt", argv[2], argv[i], k);
            if (!save(p, buf, n)) return 2;
        }
    }
    return 0;
}
