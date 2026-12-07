/* DBGHELP: BB_Support's symbol setup for crash reports succeeds; a symbol lookup
 * stops as a missing import. */
#include "rt.h"

static uint32_t sym_options;

static void d_SymSetOptions(void)
{
    sym_options = ARG(0);
    RET_STD(1, sym_options);
}

static void d_SymGetOptions(void) { RET_STD(0, sym_options); }
static void d_SymInitialize(void) { RET_STD(3, 1); }
static void d_SymCleanup(void) { RET_STD(1, 1); }
static void d_SymSetSearchPath(void) { RET_STD(2, 1); }

const NativeExport dbghelp_exports[] = {
    {"dbghelp", "SymSetOptions", d_SymSetOptions},
    {"dbghelp", "SymGetOptions", d_SymGetOptions},
    {"dbghelp", "SymInitialize", d_SymInitialize},
    {"dbghelp", "SymCleanup", d_SymCleanup},
    {"dbghelp", "SymSetSearchPath", d_SymSetSearchPath},
    {NULL, NULL, NULL},
};
