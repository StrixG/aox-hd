#include "labels.h"
#include <string.h>

// ---- labels of the mod's options ----
// The game translates its own controls through Localization\Gui by "<window>.<control>.Text". Ours are not in those tables, which lie
// in the archives, so the layout template asks for a text with {T:<English text>} and gets it from here (layout_template.cpp).
static const int kLabelIds[] = { 0x407, 0x40c, 0xc0a, 0x410, 0x415, 0x405, 0x40e, 0x419, 0x404, 0x804 };
static const int kLabelLanguages = sizeof kLabelIds / sizeof *kLabelIds;
static const struct { const char* english; const char* text[kLabelLanguages]; } kLabels[] = {
#include "labels.inc"
};

const char* label(const char* english, int languageId) {
    for (int l = 0; l < kLabelLanguages; l++)
        if (kLabelIds[l] == languageId)
            for (int i = 0; i < (int)(sizeof kLabels / sizeof *kLabels); i++)
                if (strcmp(kLabels[i].english, english) == 0) return kLabels[i].text[l];
    return english;
}
