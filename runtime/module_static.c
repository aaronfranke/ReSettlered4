/* module.h for the build with make: gen/ is linked into the program. */
#include <stdio.h>

#include "module.h"

const FuncEntry *gen_functable;
size_t gen_nfuncs;
const ModuleInfo *gen_modules;
size_t gen_nmodules;
const uint32_t *gen_hooks;
size_t gen_nhooks;

void module_init(int argc, char **argv)
{
    (void)argc;
    (void)argv;
}

void module_prepare(void) {}

bool module_translated(const char *game, const char *gen_dir)
{
    (void)game;
    (void)gen_dir;
    return true;
}

int module_launcher(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    return -1;
}

bool module_hot_wanted(const char *gen_dir)
{
    (void)gen_dir;
    return false;
}

bool module_build_hot(const char *gen_dir, char *err, size_t errsz)
{
    (void)gen_dir;
    snprintf(err, errsz, "this build has the game code linked in");
    return false;
}

int module_hot_progress(int *total)
{
    *total = 0;
    return 0;
}

const char *module_hot_compiler(void)
{
    return "GCC";
}

bool module_translate(const char *game, const char *gen_dir, char *err, size_t errsz)
{
    (void)game;
    (void)gen_dir;
    snprintf(err, errsz, "this build has the game code linked in and translates nothing");
    return false;
}

int module_translate_progress(int *total)
{
    *total = 0;
    return 0;
}

void module_load(void)
{
    gen_functable = gen_functable_def;
    gen_nfuncs = gen_nfuncs_def;
    gen_modules = gen_modules_def;
    gen_nmodules = gen_nmodules_def;
    gen_hooks = gen_hooks_def;
    gen_nhooks = gen_nhooks_def;
}
