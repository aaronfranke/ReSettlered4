/* module.h for make tcc, the program players get: it translates their copy itself
 * (--translate, a child process) and compiles gen/ and the patches with TinyCC. */
#include <dirent.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "../recomp/recomp.h"
#include "../third_party/tinycc/libtcc.h"
#include "host.h"
#include "launcher.h"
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
    S(render_on_gpu) S(vfs_lookup) S(vfs_lookup_game) S(vfs_write_path) S(vfs_delete)
    /* C library, as declared in runtime/tcclibc */
    S(memcpy) S(memmove) S(memset) S(memcmp) S(strlen) S(strcmp) S(strstr) S(strchr) S(atoi) S(snprintf)
    S(fopen) S(fread) S(fwrite) S(fclose)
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

static void add_dir(TCCState *s, const char *dir, const char *prefix)
{
    DIR *d = opendir(dir);
    if (!d)
        fatal("cannot open %s", dir);
    struct dirent *e;
    char path[2048];
    while ((e = readdir(d))) {
        size_t n = strlen(e->d_name);
        if (n > 2 && !strcmp(e->d_name + n - 2, ".c") && !strncmp(e->d_name, prefix, strlen(prefix))) {
            snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
            add_file(s, path);
        }
    }
    closedir(d);
}

static const char *self;        /* argv[0]: the program starts itself to translate */

static void rc_fatal_to_runtime(const char *msg)
{
    fatal("%s", msg);
}

void module_init(int argc, char **argv)
{
    self = argv[0];
    if (argc != 4 || strcmp(argv[1], "--translate")) {
        rc_fatal_handler = rc_fatal_to_runtime;
        return;
    }
    char config[1024];
    snprintf(config, sizeof config, "%stcc/config", SDL_GetBasePath());
    setvbuf(stdout, NULL, _IOLBF, 0);
    recomp_run(argv[2], argv[3], config);
    fflush(stdout);
    exit(0);
}

/* What gen/ was made from. A revision with "+" may hide another recompiler under
 * the same name, so such builds translate at every start. */
static void source_stamp(const char *game, char *out, size_t n)
{
    char digest[65] = "none";
    char *exe_dir = find_file(game, "Exe");
    char *exe = exe_dir ? find_file(exe_dir, "S4_Main.exe") : NULL;
    uint8_t *data;
    size_t size;
    if (exe && read_file(exe, &data, &size)) {
        sha256_hex(data, size, digest);
        free(data);
    }
    free(exe);
    free(exe_dir);
    snprintf(out, n, "ReSettlered IV %s\nS4_Main.exe %s\n", rt_revision, digest);
}

bool module_translated(const char *game, const char *gen_dir)
{
    char path[2048], stamp[256];
    snprintf(path, sizeof path, "%s/source.txt", gen_dir);
    source_stamp(game, stamp, sizeof stamp);
    uint8_t *old;
    size_t n;
    bool fresh = false;
    if (read_file(path, &old, &n)) {
        fresh = n == strlen(stamp) && !memcmp(old, stamp, n) && !strchr(rt_revision, '+');
        free(old);
    }
    return fresh;
}

bool module_translate(const char *game, const char *gen_dir, char *err, size_t errsz)
{
    char path[2048], stamp[256];
    snprintf(path, sizeof path, "%s/source.txt", gen_dir);
    remove(path);
    source_stamp(game, stamp, sizeof stamp);
    uint64_t t0 = host_time_us();
    const char *args[] = {self, "--translate", game, gen_dir, NULL};
    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void *)args);
    SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_APP);
    SDL_SetBooleanProperty(props, SDL_PROP_PROCESS_CREATE_STDERR_TO_STDOUT_BOOLEAN, true);
    SDL_Process *proc = SDL_CreateProcessWithProperties(props);
    SDL_DestroyProperties(props);
    if (!proc) {
        snprintf(err, errsz, "cannot start %s to translate the game: %s", self, SDL_GetError());
        return false;
    }
    size_t n;
    int code = -1;
    char *out = SDL_ReadProcess(proc, &n, &code);
    SDL_DestroyProcess(proc);
    /* every line goes to the log; the last one says what went wrong */
    const char *last = "";
    for (char *line = out ? strtok(out, "\r\n") : NULL; line; line = strtok(NULL, "\r\n")) {
        rt_log("translate: %s", line);
        last = line;
    }
    if (code != 0)
        snprintf(err, errsz, "translating the game in %s failed: %s", game, last[0] ? last : "no message");
    SDL_free(out);
    if (code != 0)
        return false;
    FILE *f = fopen(path, "wb");
    if (f) {
        fputs(stamp, f);
        fclose(f);
    }
    rt_log("translated the game into %s in %llu ms", gen_dir, (unsigned long long)((host_time_us() - t0) / 1000));
    return true;
}

int module_launcher(int argc, char **argv)
{
    return launcher_run(argc, argv);
}

void module_prepare(void)
{
    if (opt.gen_dir)
        return;
    if (!opt.user_dir)
        fatal("translating the game needs a data folder: give --user-dir DIR (or --gen DIR for sources made "
              "already)");
    static char gen[1100];
    snprintf(gen, sizeof gen, "%s/gen", opt.user_dir);
    char err[1400];
    if (module_translated(opt.game_dir, gen))
        rt_log("the game code in %s is current", gen);
    else if (!module_translate(opt.game_dir, gen, err, sizeof err))
        fatal("%s", err);
    opt.gen_dir = gen;
}

#ifdef _WIN32
#define HOT_FILE "hot/hot.dll"
#else
#define HOT_FILE "hot/hot.so"
#endif

/* a missing file reads as empty */
static char *read_text(const char *dir, const char *name)
{
    char path[2048];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    uint8_t *data = NULL;
    size_t n = 0;
    if (!read_file(path, &data, &n))
        n = 0;
    char *s = malloc(n + 1);
    if (n)
        memcpy(s, data, n);
    s[n] = 0;
    free(data);
    return s;
}

/* The hot functions gcc compiled (module.h), if they were built from this gen/: the
 * builder copies source.txt to hot/built.txt. */
static const HotModule *hot_open(const char *gen)
{
    char *source = read_text(gen, "source.txt"), *built = read_text(gen, "hot/built.txt");
    bool current = !strcmp(source, built);
    free(source);
    free(built);
    char path[2048];
    snprintf(path, sizeof path, "%s/%s", gen, HOT_FILE);
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    fclose(f);
    if (!current) {
        rt_log("%s was built from other game code; TinyCC compiles everything", path);
        return NULL;
    }
    SDL_SharedObject *so = SDL_LoadObject(path);
    if (!so)
        fatal("cannot load %s: %s", path, SDL_GetError());
    const HotModule *hot = (const HotModule *)(void *)SDL_LoadFunction(so, "hot_module_def");
    if (!hot)
        fatal("%s has no hot_module_def", path);
    return hot;
}

static GuestFn hot_fn(const HotModule *hot, uint32_t addr)
{
    for (size_t i = 0; i < hot->nfuncs; i++)
        if (hot->funcs[i].addr == addr)
            return hot->funcs[i].fn;
    return NULL;
}

void module_load(void)
{
    const char *gen = opt.gen_dir ? opt.gen_dir : "gen";
    uint64_t t0 = host_time_us();
    char base[1024], path[2048];
    const HotModule *hot = hot_open(gen);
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
    add_dir(s, gen, "");
    snprintf(path, sizeof path, "%s/hot", gen);
    if (hot) {
        snprintf(path, sizeof path, "%s/hot/stubs.c", gen);
        add_file(s, path);
        for (size_t i = 0; i < hot->nfuncs; i++) {
            char name[32];
            snprintf(name, sizeof name, "f_%08x_orig", hot->funcs[i].addr);
            tcc_add_symbol(s, name, (const void *)hot->funcs[i].fn);
        }
    } else
        add_dir(s, path, "code_");
    snprintf(path, sizeof path, "%s/patches/s4", base);
    add_dir(s, path, "");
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
    /* a hot function calls a hot one directly unless a patch replaces it */
    for (size_t i = 0; hot && i < hot->nslots; i++) {
        uint32_t a = hot->slots[i].addr;
        GuestFn f = mod_replaced(a) ? NULL : hot_fn(hot, a);
        if (!f) {
            char name[32];
            snprintf(name, sizeof name, "f_%08x", a);
            f = (GuestFn)tcc_get_symbol(s, name);
        }
        if (!f)
            fatal("the hot module calls 0x%08x, which the code TinyCC compiled lacks", a);
        *hot->slots[i].slot = f;
    }
    gen_functable = ft;
    gen_nfuncs = *nf;
    gen_modules = mt;
    gen_nmodules = *nm;
    gen_hooks = hk;
    gen_nhooks = *nh;
    /* the state stays alive: the code TinyCC made lives in it */
    rt_log("TinyCC compiled %s in %llu ms%s", gen, (unsigned long long)((host_time_us() - t0) / 1000),
           hot ? ", the hot functions came from " HOT_FILE : "");
}
