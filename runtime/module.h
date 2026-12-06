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

/* sorted by addr */
extern const FuncEntry gen_functable[];
extern const size_t gen_nfuncs;
/* in load order: the main executable first */
extern const ModuleInfo gen_modules[];
extern const size_t gen_nmodules;

#endif
