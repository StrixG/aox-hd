// ui_Language: the language of the game's texts.
#pragma once

int languageList(char* out, int cap);                 // {LANGUAGES} of the Options layout: every item after the first, returns the length
int textLanguage();                                   // Windows id of the language of the texts now
extern int gTextLanguage;                             // for tests: not 0 = this one, without the game
void languageTick();
void installLanguage();
