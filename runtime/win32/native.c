/* Native functions behind magic guest addresses.
 *
 * Every import the translated modules do not provide gets an address of
 * its own at NATIVE_LO + 4 * slot, implemented or not, so the loader never
 * fails. Calling a slot without an implementation stops with the import's
 * name and the caller: the list of what to write next grows from what the
 * game actually calls. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "rt.h"

typedef struct {
    char *dll, *name;           /* dll without extension, lower case */
    NativeFn fn;
} Slot;

static Slot slots[NATIVE_MAX];
static uint32_t nslots;

static const NativeExport *const tables[] = {kernel32_exports, winmm_exports, version_exports, advapi32_exports,
                                             seh_exports, user32_exports, window_exports, ddraw_exports, d3d_exports, gdi32_exports, dsound_exports, oleaut32_exports,
                                             dbghelp_exports};

static char *dll_key(const char *dll)
{
    char *k = strdup(dll);
    char *dot = strrchr(k, '.');
    if (dot)
        *dot = 0;
    for (char *p = k; *p; p++)
        *p = (char)tolower((unsigned char)*p);
    return k;
}

static NativeFn lookup(const char *dll, const char *name)
{
    for (size_t t = 0; t < sizeof tables / sizeof *tables; t++)
        for (const NativeExport *e = tables[t]; e->name; e++)
            if (!strcmp(e->dll, dll) && !strcmp(e->name, name))
                return e->fn;
    return NULL;
}

/* Imports by ordinal get the name Windows exports at that ordinal, so
 * they are implemented and reported by name. Only the ordinals the game's
 * modules use; others stay "#n". */
static const struct {
    const char *dll;
    uint16_t ordinal;
    const char *name;
} ordinal_names[] = {
    {"oleaut32", 2, "SysAllocString"},   {"oleaut32", 6, "SysFreeString"},
    {"oleaut32", 7, "SysStringLen"},     {"oleaut32", 8, "VariantInit"},
    {"oleaut32", 9, "VariantClear"},     {"oleaut32", 12, "VariantChangeType"},
    {"oleaut32", 200, "GetErrorInfo"},   {"oleaut32", 201, "SetErrorInfo"},
    {"oleaut32", 202, "CreateErrorInfo"}, {"dsound", 1, "DirectSoundCreate"},
    {"dsound", 2, "DirectSoundEnumerateA"}, {"dsound", 3, "DirectSoundEnumerateW"},
};

uint32_t native_address(const char *dll, const char *name, uint16_t ordinal)
{
    char *key = dll_key(dll), ordname[16];
    for (size_t i = 0; !name && i < sizeof ordinal_names / sizeof *ordinal_names; i++)
        if (!strcmp(ordinal_names[i].dll, key) && ordinal_names[i].ordinal == ordinal)
            name = ordinal_names[i].name;
    if (!name) {
        snprintf(ordname, sizeof ordname, "#%u", ordinal);
        name = ordname;
    }
    for (uint32_t i = 0; i < nslots; i++)
        if (!strcmp(slots[i].dll, key) && !strcmp(slots[i].name, name)) {
            free(key);
            return NATIVE_LO + i * NATIVE_SLOT;
        }
    if (nslots == NATIVE_MAX)
        fatal("more than %u native imports", NATIVE_MAX);
    Slot *s = &slots[nslots];
    s->dll = key;
    s->name = strdup(name);
    s->fn = lookup(key, name);
    return NATIVE_LO + nslots++ * NATIVE_SLOT;
}

bool is_native(uint32_t addr)
{
    return addr >= NATIVE_LO && (addr - NATIVE_LO) / NATIVE_SLOT < nslots;
}

const char *native_name(uint32_t addr)
{
    static char buf[256];
    if (!is_native(addr))
        return "?";
    const Slot *s = &slots[(addr - NATIVE_LO) / NATIVE_SLOT];
    snprintf(buf, sizeof buf, "%s!%s", s->dll, s->name);
    return buf;
}

void native_call(uint32_t addr)
{
    if (!is_native(addr) || (addr - NATIVE_LO) % NATIVE_SLOT)
        fatal("call to 0x%08x in the native range, which no import uses (return address 0x%08x)", addr, RD(ESP));
    const Slot *s = &slots[(addr - NATIVE_LO) / NATIVE_SLOT];
    if (!s->fn)
        fatal("missing import %s!%s, called from 0x%08x (%s)", s->dll, s->name, RD(ESP) , module_name_at(RD(ESP)));
    LOGV("%s!%s from 0x%08x", s->dll, s->name, RD(ESP));
    s->fn();
}
