/* OLEAUT32: BSTR strings and VARIANTs.
 *
 * MapAccess and SaveGameAccess pass map and save game names as BSTRs:
 * UTF-16 text with its length in bytes in the dword before it and a NUL
 * after it, allocated by the system so either side can free it. Here they
 * live on the process heap. */
#include <string.h>

#include "rt.h"

#define VT_EMPTY 0
#define VT_BSTR 8

static uint32_t bstr_alloc(uint32_t src, uint32_t chars)
{
    uint32_t p = heap_alloc(process_heap(), 4 + 2 * chars + 2, false);
    if (!p)
        return 0;
    WD(p, 2 * chars);
    if (src)
        memmove(MEM + p + 4, MEM + src, 2 * (size_t)chars);
    else
        memset(MEM + p + 4, 0, 2 * (size_t)chars);
    WW(p + 4 + 2 * chars, 0);
    return p + 4;
}

static void bstr_free(uint32_t b)
{
    if (b)
        heap_free(process_heap(), b - 4);
}

/* SysAllocString(OLECHAR *): NULL for NULL */
static void o_SysAllocString(void)
{
    uint32_t s = ARG(0), n = 0;
    if (!s) {
        RET_STD(1, 0);
        return;
    }
    while (RW(s + 2 * n))
        n++;
    RET_STD(1, bstr_alloc(s, n));
}

static void o_SysFreeString(void)
{
    bstr_free(ARG(0));
    RET_STD(1, 0);
}

static void o_SysStringLen(void) { RET_STD(1, ARG(0) ? RD(ARG(0) - 4) / 2 : 0); }

/* VARIANT: vt (WORD) at 0, the value at 8, 16 bytes in all */
static void o_VariantInit(void)
{
    memset(MEM + ARG(0), 0, 16);
    RET_STD(1, 0);
}

static void o_VariantClear(void)
{
    uint32_t v = ARG(0);
    uint16_t vt = RW(v);
    if (vt == VT_BSTR)
        bstr_free(RD(v + 8));
    else if (vt > 0x11 && vt != 0x13)
        /* objects, arrays and references need their own release */
        fatal("VariantClear of a VARIANT of type %u, called from 0x%08x", vt, RD(ESP));
    WW(v, VT_EMPTY);
    RET_STD(1, 0);
}

const NativeExport oleaut32_exports[] = {
    {"oleaut32", "SysAllocString", o_SysAllocString},
    {"oleaut32", "SysFreeString", o_SysFreeString},
    {"oleaut32", "SysStringLen", o_SysStringLen},
    {"oleaut32", "VariantInit", o_VariantInit},
    {"oleaut32", "VariantClear", o_VariantClear},
    {NULL, NULL, NULL},
};
