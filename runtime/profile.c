/* --profile FILE: a sampling profiler for finding where the game spends
 * its time (a debugging tool, not part of how the game runs).
 *
 * A host thread looks at the top of the shadow stack every millisecond.
 * The top entry is the return address of the innermost call, so the
 * function running is the target of the call just before it: read from
 * the call instruction in guest memory (E8 rel32, or FF 15 [slot] for an
 * import). Indirect calls through registers count for their caller. The
 * reads race with the game thread on purpose; a sample now and then that
 * lands between a push and its update does not change the picture. */
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "rt.h"

typedef struct {
    uint32_t fn;
    uint64_t n;
} Count;

#define MAX_COUNTS 65536
static Count counts[MAX_COUNTS];
static uint64_t total, unknown;
static const char *out_path;
static uint64_t from_ms;
static SDL_AtomicInt stop;

static void count(uint32_t fn)
{
    uint32_t h = (fn * 2654435761u) % MAX_COUNTS;
    for (uint32_t k = 0; k < MAX_COUNTS; k++, h = (h + 1) % MAX_COUNTS) {
        if (counts[h].fn == fn || !counts[h].fn) {
            counts[h].fn = fn;
            counts[h].n++;
            return;
        }
    }
}

/* the function running when the innermost call returns to ret */
static uint32_t running(uint32_t ret)
{
    if (ret < 0x10000 || ret >= REGION_LO)
        return 0;
    if (RB(ret - 5) == 0xe8)
        return ret + RD(ret - 4);
    if (RB(ret - 6) == 0xff && RB(ret - 5) == 0x15)
        return RD(RD(ret - 4));
    return function_before(ret);
}

static int sampler(void *unused)
{
    (void)unused;
    while (!SDL_GetAtomicInt(&stop)) {
        SDL_Delay(1);
        if (SDL_GetTicks() < from_ms)
            continue;
        uint32_t top = rt_shadow_top;
        if (!top || top > SHADOW_MAX) {
            unknown++;
            continue;
        }
        uint32_t fn = running(rt_shadow[top - 1]);
        total++;
        if (fn)
            count(fn);
        else
            unknown++;
    }
    return 0;
}

static int by_count(const void *a, const void *b)
{
    const Count *x = a, *y = b;
    return x->n < y->n ? 1 : x->n > y->n ? -1 : 0;
}

static void report(void)
{
    SDL_SetAtomicInt(&stop, 1);
    SDL_Delay(5);
    FILE *f = fopen(out_path, "w");
    if (!f)
        return;
    Count *c = malloc(sizeof counts);
    memcpy(c, counts, sizeof counts);
    qsort(c, MAX_COUNTS, sizeof *c, by_count);
    /* per module: a module's own functions, natives by DLL */
    char mods[64][64];
    uint64_t mn[64] = {0};
    int nm = 0;
    for (int i = 0; i < MAX_COUNTS && c[i].n; i++) {
        char name[64];
        if (is_native(c[i].fn))
            snprintf(name, sizeof name, "native %.40s", native_name(c[i].fn));
        else
            snprintf(name, sizeof name, "%s", module_name_at(c[i].fn));
        char *plus = strchr(name, '+'), *bang = strchr(name, '!');
        if (plus)
            *plus = 0;
        if (bang)
            *bang = 0;
        int k = 0;
        while (k < nm && strcmp(mods[k], name))
            k++;
        if (k == nm && nm < 64)
            snprintf(mods[nm++], sizeof mods[0], "%s", name);
        if (k < 64)
            mn[k] += c[i].n;
    }
    fprintf(f, "%llu samples, %llu without a known function\n\nby module:\n", (unsigned long long)total,
            (unsigned long long)unknown);
    for (int k = 0; k < nm; k++)
        fprintf(f, "  %5.1f%%  %s\n", total ? 100.0 * (double)mn[k] / (double)total : 0.0, mods[k]);
    fprintf(f, "\ntop functions:\n");
    for (int i = 0; i < 60 && c[i].n; i++)
        fprintf(f, "  %5.1f%%  0x%08x  %s\n", 100.0 * (double)c[i].n / (double)total, c[i].fn,
                is_native(c[i].fn) ? native_name(c[i].fn) : module_name_at(c[i].fn));
    fclose(f);
    free(c);
}

void profile_start(unsigned from, const char *path)
{
    from_ms = from;
    out_path = path;
    if (!SDL_CreateThread(sampler, "profile", NULL))
        fatal("--profile: no thread: %s", SDL_GetError());
    atexit(report);
}
