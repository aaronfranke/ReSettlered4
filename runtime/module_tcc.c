/* module.h for the build "make tcc": TinyCC compiles the generated sources
 * and the patches into memory when the program starts, as ReSettlered II's
 * launcher does, so a release could carry nothing made from the game.
 *
 * For now this build compiles an existing gen/ (--gen DIR, default gen)
 * and exists to measure TinyCC's code against gcc's (docs/roadmap.md,
 * milestone 5); the recompiler is not linked in yet. TinyCC reads its
 * headers from tcc/ next to the program (the Makefile fills it): include/
 * (TinyCC's own and runtime/tcclibc), runtime/, patches/ and lib/. The
 * game code reaches the runtime and the C library only through the table
 * below. */
#include <dirent.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "../third_party/tinycc/libtcc.h"
#include "host.h"
#include "mod.h"
#include "rt.h"

const FuncEntry *gen_functable;
size_t gen_nfuncs;
const ModuleInfo *gen_modules;
size_t gen_nmodules;
const uint32_t *gen_hooks;
size_t gen_nhooks;

#define S(name) {#name, (const void *)&name},
static const struct {
    const char *name;
    const void *addr;
} exports[] = {
    /* runtime, for the generated code */
    S(cpu) S(rt_shadow) S(rt_shadow_top) S(rt_yield_pending) S(rt_yield)
    S(rt_bad_jump) S(rt_bad_ret) S(rt_call) S(rt_div0) S(rt_fallthrough) S(rt_in8) S(rt_in16) S(rt_in32)
    S(rt_int) S(rt_jump) S(rt_load_seg) S(rt_noreturn) S(rt_out8) S(rt_out16) S(rt_out32)
    S(rt_ret_mismatch) S(rt_special) S(rt_unimpl)
    S(mod_hook) S(rt_bad_hook) S(mod_note_hook)
    /* runtime, for the patches */
    S(mod_note_replace) S(mod_register) S(rt_log) S(host_time_us) S(settings_get) S(fatal)
    S(render_on_gpu)
    /* C library, as declared in runtime/tcclibc */
    S(memcpy) S(memmove) S(memset) S(memcmp) S(strlen) S(strcmp)
    S(fabs) S(floor) S(ceil) S(trunc) S(nearbyint) S(sqrt) S(sin) S(cos) S(tan) S(atan2) S(exp2) S(log2)
    S(remainder) S(frexp) S(ldexp)
};
#undef S

static void on_error(void *opaque, const char *msg)
{
    (void)opaque;
    rt_log("tcc: %s", msg);
}

static void add_file(TCCState *s, const char *path)
{
    if (tcc_add_file(s, path) < 0)
        fatal("TinyCC could not compile %s (see the messages above)", path);
}

static void add_dir(TCCState *s, const char *dir)
{
    DIR *d = opendir(dir);
    if (!d)
        fatal("cannot open %s", dir);
    struct dirent *e;
    char path[2048];
    while ((e = readdir(d))) {
        size_t n = strlen(e->d_name);
        if (n > 2 && !strcmp(e->d_name + n - 2, ".c")) {
            snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
            add_file(s, path);
        }
    }
    closedir(d);
}

void module_load(void)
{
    const char *gen = opt.gen_dir ? opt.gen_dir : "gen";
    uint64_t t0 = host_time_us();
    char base[1024], path[2048];
    snprintf(base, sizeof base, "%stcc", SDL_GetBasePath());
    TCCState *s = tcc_new();
    if (!s)
        fatal("cannot start TinyCC");
    tcc_set_error_func(s, NULL, on_error);
    tcc_set_lib_path(s, base);
    tcc_set_options(s, "-nostdinc -nostdlib -w");
    tcc_set_output_type(s, TCC_OUTPUT_MEMORY);
    snprintf(path, sizeof path, "%s/include", base);
    tcc_add_sysinclude_path(s, path);
    snprintf(path, sizeof path, "%s/runtime", base);
    tcc_add_include_path(s, path);
    snprintf(path, sizeof path, "%s/patches/s4/gog", base);
    tcc_add_include_path(s, path);
    tcc_add_include_path(s, gen);
    add_dir(s, gen);
    snprintf(path, sizeof path, "%s/patches/s4", base);
    add_dir(s, path);
    snprintf(path, sizeof path, "%s/lib/builtin.c", base);
    add_file(s, path);
#ifdef __x86_64__
    /* helpers for conversions x86-64 has no instruction for */
    snprintf(path, sizeof path, "%s/lib/libtcc1.c", base);
    add_file(s, path);
#endif
#ifdef _WIN32
    /* TinyCC's own __chkstk for stack frames of 4 KiB and more */
    snprintf(path, sizeof path, "%s/lib/chkstk.S", base);
    add_file(s, path);
#endif
    /* the constructors that register the patches (mod.h), named as in
     * TinyCC's runmain.c */
    if (tcc_compile_string(s, "#ifdef __leading_underscore\n# define _(s) s\n#else\n# define _(s) _##s\n#endif\n"
                              "extern void (*_(_init_array_start)[])(void);\n"
                              "extern void (*_(_init_array_end)[])(void);\n"
                              "void s4r_run_ctors(void)\n"
                              "{ for (void (**p)(void) = _(_init_array_start); p != _(_init_array_end); p++) (*p)(); }\n") < 0)
        fatal("TinyCC could not compile the constructor call");
    for (size_t i = 0; i < sizeof exports / sizeof exports[0]; i++)
        tcc_add_symbol(s, exports[i].name, exports[i].addr);
    if (tcc_relocate(s) < 0)
        fatal("TinyCC could not link the game code (see the messages above)");
    void (*run_ctors)(void) = tcc_get_symbol(s, "s4r_run_ctors");
    const FuncEntry *ft = tcc_get_symbol(s, "gen_functable_def");
    const size_t *nf = tcc_get_symbol(s, "gen_nfuncs_def");
    const ModuleInfo *mt = tcc_get_symbol(s, "gen_modules_def");
    const size_t *nm = tcc_get_symbol(s, "gen_nmodules_def");
    const uint32_t *hk = tcc_get_symbol(s, "gen_hooks_def");
    const size_t *nh = tcc_get_symbol(s, "gen_nhooks_def");
    if (!run_ctors || !ft || !nf || !mt || !nm || !hk || !nh)
        fatal("the code TinyCC compiled from %s lacks its tables", gen);
    run_ctors();
    gen_functable = ft;
    gen_nfuncs = *nf;
    gen_modules = mt;
    gen_nmodules = *nm;
    gen_hooks = hk;
    gen_nhooks = *nh;
    /* the state stays alive: the code TinyCC made lives in it */
    rt_log("TinyCC compiled %s in %llu ms", gen, (unsigned long long)((host_time_us() - t0) / 1000));
}
