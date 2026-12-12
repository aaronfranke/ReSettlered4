/* What the runtime takes from gen/: the translated functions and the
 * modules they came from. */
#ifndef S4R_MODULE_H
#define S4R_MODULE_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t addr;
    void (*fn)(void);
} FuncEntry;

typedef struct {
    const char *name;           /* file name, e.g. "S4_Main.exe" */
    const char *file;           /* path in the game folder, e.g. "Exe/S4_Main.exe" */
    const char *sha256;         /* of the file the code was translated from */
    uint32_t base, size, entry; /* entry 0: none */
    int is_dll;
    int on_demand;              /* mapped at start, DllMain on the first LoadLibraryA */
} ModuleInfo;

/* The hot module: the functions a config lists as "hot", compiled by gcc into a DLL or
 * shared object (gen/hot/link.c). Each slot is a game function the hot code calls. */
typedef struct {
    uint32_t addr;
    void (**slot)(void);
} HotSlot;

typedef struct {
    const FuncEntry *funcs;
    size_t nfuncs;
    const HotSlot *slots;
    size_t nslots;
} HotModule;

#ifdef _WIN32
#define HOT_EXPORT __declspec(dllexport)
#else
#define HOT_EXPORT __attribute__((visibility("default")))
#endif

/* What gen/ defines: the functions sorted by addr, and the modules in
 * load order with the main executable first. */
extern const FuncEntry gen_functable_def[];
extern const size_t gen_nfuncs_def;
extern const ModuleInfo gen_modules_def[];
extern const size_t gen_nmodules_def;
/* the instructions the configs put a patch hook before ("hooks") */
extern const uint32_t gen_hooks_def[];
extern const size_t gen_nhooks_def;

/* The same tables as the runtime sees them, set by module_load: from the linked gen/
 * (module_static.c) or from what TinyCC compiled at start (module_tcc.c). */
extern const FuncEntry *gen_functable;
extern size_t gen_nfuncs;
extern const ModuleInfo *gen_modules;
extern size_t gen_nmodules;
extern const uint32_t *gen_hooks;
extern size_t gen_nhooks;
void module_load(void);

/* The program for players translates the game itself (--translate GAME OUT, first in
 * main) and keeps gen/ in the data folder current; the make build has gen/ linked in. */
#include <stdbool.h>
void module_init(int argc, char **argv);
void module_prepare(void);
bool module_translated(const char *game, const char *gen_dir);
/* the launcher window (launcher.c) when no game folder was given: the
 * program's exit code, or -1 in the build with make, which has none */
int module_launcher(int argc, char **argv);
bool module_translate(const char *game, const char *gen_dir, char *err, size_t errsz);
/* modules translated so far, and of how many (0 until the translator says), while
 * module_translate runs on another thread */
int module_translate_progress(int *total);
/* The hot module (gen/hot/): wanted when a compiler ships with the program and gen_dir has no
 * current module and no failed build of the same code; built on three quarters of the cores. */
bool module_hot_wanted(const char *gen_dir);
bool module_build_hot(const char *gen_dir, char *err, size_t errsz);
/* files compiled so far, and of how many, while module_build_hot runs on another thread */
int module_hot_progress(int *total);
/* the compiler's name for the player: GCC or Clang */
const char *module_hot_compiler(void);

int recomplauncher_prepare(const char *data, const char *input);

#endif
