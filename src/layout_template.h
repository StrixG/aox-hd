// GUI layout templates xmlmod\layouts\<path> (built by tools\make_layouts.py, syntax described in layout_template.cpp).
#pragma once
#include <windows.h>

struct Tpl { unsigned h; bool loaded, all; char* text; int len; };   // all = also applies at 1280x1024
extern char gLayoutRoot[MAX_PATH];                    // folder with the templates; empty = <exe folder>\xmlmod\layouts
Tpl* getTemplate(const char* path);                   // read on first use and kept; 0 = none
// expands a template into out; returns the length, or -1 if it does not fit in cap or an expression is broken
int evalTemplate(const Tpl* t, char* out, unsigned cap, int W, int H);
