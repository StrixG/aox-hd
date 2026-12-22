// The game loads this DLL in place of libxml2.dll (see tools\mkexe.py): every import is forwarded to the real one.
// Exports are listed in aoxhook.def. xmlFree is a data export, the two memory parsers also install the VFS hook.
#include "libxml_proxy.h"
#include "vfs.h"
#include <windows.h>

#define FORWARDED(X) \
    X(xmlNewChild) \
    X(xmlAddChild) \
    X(xmlDocDumpFormatMemory) \
    X(xmlAllocOutputBuffer) \
    X(xmlSaveFormatFileTo) \
    X(xmlLineNumbersDefault) \
    X(xmlSetGenericErrorFunc) \
    X(xmlParseDocument) \
    X(xmlFreeParserCtxt) \
    X(xmlGetProp) \
    X(xmlNodeGetContent) \
    X(xmlDocGetRootElement) \
    X(__xmlIndentTreeOutput) \
    X(xmlSaveFormatFileEnc) \
    X(xmlFreeDoc) \
    X(xmlNewDoc) \
    X(xmlNewDocNode) \
    X(xmlDocSetRootElement) \
    X(xmlSetProp) \
    X(xmlNewText) \
    X(xmlStrcmp)

#define THUNK(name) \
    static void* p_##name; \
    extern "C" __declspec(naked) void T_##name() { __asm { jmp dword ptr [p_##name] } }
FORWARDED(THUNK)
#define ENTRY(name) { #name, &p_##name },
static const struct { const char* name; void** ptr; } kThunks[] = { FORWARDED(ENTRY) };

extern "C" void* g_xmlFree = 0;
typedef void* (__cdecl *PFN2)(const char*, int);
static PFN2 realParseMemory, realCreateMemCtxt;

void initLibxml() {
    if (realParseMemory) return;
    HMODULE m = LoadLibraryA("libxml2.dll");
    realParseMemory = (PFN2)GetProcAddress(m, "xmlParseMemory");
    realCreateMemCtxt = (PFN2)GetProcAddress(m, "xmlCreateMemoryParserCtxt");
    for (int i = 0; i < (int)(sizeof kThunks / sizeof *kThunks); i++) *kThunks[i].ptr = (void*)GetProcAddress(m, kThunks[i].name);
    void** pf = (void**)GetProcAddress(m, "xmlFree"); if (pf) g_xmlFree = *pf;
}
extern "C" void* __cdecl xmlParseMemory(const char* b, int n) { initLibxml(); installVfsHook(); return realParseMemory(b, n); }
extern "C" void* __cdecl xmlCreateMemoryParserCtxt(const char* b, int n) { initLibxml(); installVfsHook(); return realCreateMemCtxt(b, n); }
