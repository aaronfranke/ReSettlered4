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

/* What gen/ defines: the functions sorted by addr, and the modules in
 * load order with the main executable first. */
extern const FuncEntry gen_functable_def[];
extern const size_t gen_nfuncs_def;
extern const ModuleInfo gen_modules_def[];
extern const size_t gen_nmodules_def;
/* the instructions the configs put a patch hook before ("hooks") */
extern const uint32_t gen_hooks_def[];
extern const size_t gen_nhooks_def;

/* The same tables as the runtime sees them, set by module_load: from the
 * linked gen/ (module_static.c) or from the code TinyCC compiled at start
 * (module_tcc.c, the build "make tcc"). */
extern const FuncEntry *gen_functable;
extern size_t gen_nfuncs;
extern const ModuleInfo *gen_modules;
extern size_t gen_nmodules;
extern const uint32_t *gen_hooks;
extern size_t gen_nhooks;
void module_load(void);

/* The program for players (module_tcc.c) translates the game itself: first
 * thing in main, --translate GAME OUT runs the recompiler and exits;
 * module_prepare makes gen/ in the data folder current for opt.game_dir
 * unless --gen named sources. The build with make has gen/ linked in, and
 * these do nothing there. */
#include <stdbool.h>
void module_init(int argc, char **argv);
void module_prepare(void);
bool module_translated(const char *game, const char *gen_dir);
/* the launcher window (launcher.c) when no game folder was given: the
 * program's exit code, or -1 in the build with make, which has none */
int module_launcher(int argc, char **argv);
bool module_translate(const char *game, const char *gen_dir, char *err, size_t errsz);

#endif
