#include "close_confirm.h"
#include "hook.h"
#include "game.h"
#include <string.h>

// ---- Alt+F4 / closing the window, with a confirmation ----
// The game's window procedure drops WM_CLOSE, but the engine has a "close requested" flag, GUI manager *(0xf9a494)+0x175:
// the message pump 0x6d3170 returns false while it is set. The match loop 0x453ce0 then opens its own "are you sure" box
// (0x44d3a0(6, confirm): exit code 6 = leave the program) and clears the flag; menus just shut the game down, so there we
// ask first with the engine's message box 0x416950(text, caption, button1, button2) (3 = Yes, 4 = No; it returns box+0x2f0).
// The pressed button is stored at box+0x398 (not initialized by the constructor). The window procedure only sets
// gCloseReq; the GUI is touched from the frame hook, outside of message handling.
static volatile bool gCloseReq;
static unsigned char* gCloseBox;                              // our message box while it exists
static void* gCloseVt[1 + 64];                                // its vtable (with the RTTI slot), destructor replaced
typedef void* (__fastcall *PFNDTOR)(void* self, void* edx, int del);
static void* __fastcall HCloseBoxDtor(void* self, void* edx, int del) {   // the engine may destroy the box with its parent
    if (self == gCloseBox) gCloseBox = 0;
    return ((PFNDTOR)at(0x52f2c0))(self, edx, del);
}
static void openCloseBox() {
    char* text = 0;                                           // engine string: refcount at -4, block starts at -0xc
    ((void* (__cdecl*)(char**, const char*, const char*))at(0x402d40))(&text, (const char*)at(0x9bfc4c), (const char*)at(0x9b87ac));   // Menu.Main.ConfirmQuit
    unsigned char* box = ((unsigned char* (__cdecl*)(const char*, const char*, int, int))at(0x416950))(text, "", 3, 4) - 0x2f0;
    if (--*(int*)(text - 4) == 0) ((void (__cdecl*)(void*, int))at(0x7e61d0))(text - 0xc, 1);
    *(int*)(box + 0x398) = 0;
    memcpy(gCloseVt, *(void***)box - 1, sizeof gCloseVt);
    gCloseVt[1 + 13] = (void*)HCloseBoxDtor;
    *(void***)box = gCloseVt + 1;
    gCloseBox = box;
}
void closeTick() {
    unsigned char* gui = guiManager();
    if (!gui || !*(void**)(gui + 0x66a8)) return;             // no GUI desktop yet
    unsigned char* match = currentMatch();
    if (gCloseBox) {
        gCloseReq = false;
        int res = *(int*)(gCloseBox + 0x398);
        if (!res) return;
        HCloseBoxDtor(gCloseBox, 0, 1);
        if (res != 3) return;
        if (match) ((void (__fastcall*)(void*, void*, int, int))at(0x44d3a0))(match, 0, 6, 0);
        else gui[0x175] = 1;
        return;
    }
    if (!gCloseReq) return;
    gCloseReq = false;
    // the match loop ignores the request in these states (same test as at 0x453dd7), use our box then
    bool ignored = match && (*(int*)(match + 0x2f8) || *(int*)(match + 0x368) || (*(unsigned*)at(0xaa5c50) >> 12 & 1));
    if (match && !ignored) gui[0x175] = 1;
    else openCloseBox();
}
void requestClose() { gCloseReq = true; }
