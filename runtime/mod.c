/* Patches and mods: registration, and the check that every replacement
 * names a real function start and won over the weak alias at link time
 * (a misspelt address would otherwise just never run). */
#include "mod.h"

static Mod *mods;

typedef struct {
    uint32_t addr;
    GuestFn fn;
    const char *file;
    int line;
} Replace;

#define MAX_REPLACES 256
static Replace replaces[MAX_REPLACES];
static int nreplaces;

void mod_register(Mod *m)
{
    m->next = mods;
    mods = m;
}

void mod_note_replace(uint32_t addr, GuestFn fn, const char *file, int line)
{
    if (nreplaces == MAX_REPLACES)
        fatal("more than %d replaced game functions", MAX_REPLACES);
    replaces[nreplaces++] = (Replace){addr, fn, file, line};
}

void mods_init(void)
{
    for (int i = 0; i < nreplaces; i++) {
        const Replace *r = &replaces[i];
        GuestFn f = find_function(r->addr);
        if (!f)
            fatal("%s:%d replaces 0x%08x, which is no function start", r->file, r->line, r->addr);
        if (f != r->fn)
            fatal("%s:%d replaces 0x%08x, but the game still calls the original (not linked in?)", r->file, r->line,
                  r->addr);
    }
    for (Mod *m = mods; m; m = m->next) {
        rt_log("patch %s", m->name);
        if (m->init)
            m->init();
    }
}
