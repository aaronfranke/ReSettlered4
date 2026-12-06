/* module.h for the build with make: gen/ is linked into the program. */
#include "module.h"

const FuncEntry *gen_functable;
size_t gen_nfuncs;
const ModuleInfo *gen_modules;
size_t gen_nmodules;
const uint32_t *gen_hooks;
size_t gen_nhooks;

void module_load(void)
{
    gen_functable = gen_functable_def;
    gen_nfuncs = gen_nfuncs_def;
    gen_modules = gen_modules_def;
    gen_nmodules = gen_nmodules_def;
    gen_hooks = gen_hooks_def;
    gen_nhooks = gen_nhooks_def;
}
