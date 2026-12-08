/* Reads config/modules.json, maps each module at its run-time base, analyses and translates
 * it into gen/ (funcs.h, code_NNN.c, functable.c, modules.c, analysis.log). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "recomp.h"

#define FUNCS_PER_FILE 150
/* small, so gcc compiles the hot files on many cores at once */
#define HOT_PER_FILE 8

typedef struct {
    char *file;                 /* relative to the game directory */
    char *name;                 /* file name without directories */
    char sha[65];
    uint8_t *raw;
    size_t raw_size;
    PEFile pe;
    uint32_t base;
    uint8_t *mem;
    Json *cfg;
    bool on_demand;             /* DllMain waits for LoadLibraryA */
    Analyzer an;
    Program prog;
    Map hot;                    /* "hot": functions gcc compiles where the player has it */
} Module;

static char *path_join(const char *a, const char *b)
{
    size_t la = strlen(a);
    char *s = xmalloc(la + strlen(b) + 2);
    sprintf(s, "%s%s%s", a, la && a[la - 1] != '/' ? "/" : "", b);
    return s;
}

static Json *load_json(const char *path)
{
    uint8_t *data;
    size_t size;
    if (!read_file(path, &data, &size))
        rc_fatal("cannot read %s", path);
    char *text = xmalloc(size + 1);
    memcpy(text, data, size);
    text[size] = 0;
    free(data);
    char err[256];
    Json *j = json_parse(text, err, sizeof err);
    if (!j)
        rc_fatal("%s: %s", path, err);
    free(text);
    return j;
}

static uint32_t cfg_u32(const Json *j)
{
    return (uint32_t)json_int(j);
}

static void cfg_list(const Json *cfg, const char *key, U32Vec *out)
{
    const Json *a = cfg ? json_get(cfg, key) : NULL;
    if (!a)
        return;
    if (a->type != J_ARR)
        rc_fatal("config key %s must be a list", key);
    for (size_t i = 0; i < a->n; i++)
        vec_push(out, cfg_u32(a->items[i]));
}

/* The game folder's file matching rel without case, a directory level at a time: the
 * configs use the game's names, the disk may differ. */
static char *resolve(const char *game_dir, const char *rel)
{
    char *cur = xstrdup(game_dir);
    char *copy = xstrdup(rel);
    for (char *part = strtok(copy, "/"); part; part = strtok(NULL, "/")) {
        char *found = find_file(cur, part);
        if (!found)
            rc_fatal("%s: no %s in %s", rel, part, cur);
        free(cur);
        cur = found;
    }
    free(copy);
    return cur;
}

static bool overlaps_any(Module *mods, size_t n, uint32_t base, uint32_t size)
{
    for (size_t i = 0; i < n; i++) {
        uint64_t lo = mods[i].base, hi = lo + mods[i].pe.size_of_image;
        if ((uint64_t)base < hi && (uint64_t)base + size > lo)
            return true;
    }
    return false;
}

/* The preferred base, or the config's, or the first free 64 KiB slot above
 * the preferred base, as Windows would pick one. */
static uint32_t choose_base(Module *mods, size_t n, Module *m)
{
    const Json *b = m->cfg ? json_get(m->cfg, "base") : NULL;
    uint32_t base = b ? cfg_u32(b) : m->pe.image_base;
    uint32_t size = (m->pe.size_of_image + 0xffff) & ~0xffffu;
    if (!overlaps_any(mods, n, base, size))
        return base;
    if (!m->pe.has_reloc_dir)
        rc_fatal("%s cannot move from 0x%x and collides with another module", m->file, base);
    for (uint32_t a = (base + 0xffff) & ~0xffffu; a < 0x7fff0000u; a += 0x10000)
        if (!overlaps_any(mods, n, a, size))
            return a;
    rc_fatal("no room for %s", m->file);
}

static void write_text(const char *dir, const char *name, Buf *b)
{
    char *p = path_join(dir, name);
    /* unchanged files keep their time stamp, so make rebuilds only what changed */
    write_if_changed(p, b->s ? b->s : "", b->len);
    free(p);
    buf_free(b);
}

static char *c_string(const char *s)
{
    Buf b = {0};
    buf_add(&b, "\"");
    for (; *s; s++) {
        if (*s == '\\' || *s == '"')
            buf_addn(&b, "\\", 1);
        buf_addn(&b, s, 1);
    }
    buf_add(&b, "\"");
    return b.s;
}

enum { B_MISSED, B_REACHED, B_DATA, B_PADDING };

typedef struct {
    uint64_t reached, padding, data, missed, pointed;
} Coverage;

/* the no-op instructions VC6 puts between a function's last jump and its switch table */
static size_t filler_len(const uint8_t *p, size_t n)
{
    static const struct {
        uint8_t len, b[7];
    } fill[] = {
        {7, {0x8d, 0xa4, 0x24, 0, 0, 0, 0}}, {6, {0x8d, 0x9b, 0, 0, 0, 0}}, {4, {0x8d, 0x64, 0x24, 0}},
        {3, {0x8d, 0x49, 0}}, {2, {0x8b, 0xff}}, {2, {0x8b, 0xc0}}, {1, {0x90}},
    };
    for (size_t i = 0; i < sizeof fill / sizeof *fill; i++)
        if (fill[i].len <= n && !memcmp(p, fill[i].b, fill[i].len))
            return fill[i].len;
    return 0;
}

static bool all_fillers(const uint8_t *p, size_t n)
{
    size_t k;
    while (n && (k = filler_len(p, n)) != 0) {
        p += k;
        n -= k;
    }
    return !n;
}

static void mark_tables(const Map *tables, uint32_t lo, uint32_t size, uint8_t *cls)
{
    for (size_t i = 0; i < tables->cap; i++) {
        if (tables->state[i] != 1)
            continue;
        const Table *t = tables->vals[i];
        uint64_t start = (uint64_t)tables->keys[i] + 4 * t->first - 4 * (uint64_t)t->below;
        for (uint64_t a = start; a < start + 4 * t->n; a++)
            if (a >= lo && a - lo < size && cls[a - lo] == B_MISSED)
                cls[a - lo] = B_DATA;
    }
}

/* Sorts every byte of the module's code sections into reached instructions,
 * padding, data (switch tables and their byte index tables, also those of code
 * nothing reaches) and code the analysis missed, and logs every missed
 * stretch of 16 bytes or more. Padding and data are no code: the coverage the
 * recompiler prints is reached / (reached + missed). */
static Coverage code_coverage(Module *m, Buf *log)
{
    Coverage c = {0};
    Map starts = {0};           /* missed stretch -> its length */
    for (int s = 0; s < m->pe.nsec; s++) {
        const PESection *sec = &m->pe.sec[s];
        if (!(sec->flags & (PE_SCN_CODE | PE_SCN_EXEC)) || !sec->vsize)
            continue;
        uint32_t lo = m->base + sec->rva, size = sec->vsize;
        const uint8_t *p = m->mem + sec->rva;
        uint8_t *cls = xcalloc(size, 1);
        for (size_t k = 0; k < m->an.insns.cap; k++) {
            if (m->an.insns.state[k] != 1)
                continue;
            const Insn *in = m->an.insns.vals[k];
            for (uint32_t a = in->addr; a < INSN_END(in); a++)
                if (a >= lo && a - lo < size)
                    cls[a - lo] = B_REACHED;
        }
        mark_tables(&m->an.tables, lo, size, cls);
        mark_tables(&m->an.call_tables, lo, size, cls);
        for (size_t k = 0; k < m->an.img.table_bytes.cap; k++) {
            uint32_t a = m->an.img.table_bytes.keys[k];
            if (m->an.img.table_bytes.state[k] == 1 && a >= lo && a - lo < size && cls[a - lo] == B_MISSED)
                cls[a - lo] = B_DATA;
        }
        /* two or more dwords in a row pointing into code: a table of code nothing reaches */
        for (uint32_t i = 0; i + 8 <= size; i++) {
            uint32_t n = 0, v;
            while (i + 4 * n + 4 <= size && !memchr(cls + i + 4 * n, B_REACHED, 4) &&
                   img_u32(&m->an.img, lo + i + 4 * n, &v) && img_is_code(&m->an.img, v))
                n++;
            if (n >= 2) {
                memset(cls + i, B_DATA, 4 * n);
                i += 4 * n - 1;
            }
        }
        /* a byte index table follows its dword table and holds slot numbers;
         * fillers before a table align it */
        for (uint32_t i = 0; i < size;) {
            if (cls[i] != B_DATA) {
                i++;
                continue;
            }
            uint32_t j = i;
            while (j < size && cls[j] == B_DATA)
                j++;
            uint32_t b = i;
            while (b > 0 && cls[b - 1] == B_MISSED)
                b--;
            if (i - b <= 7 && all_fillers(p + b, i - b))
                memset(cls + b, B_PADDING, i - b);
            uint32_t slots = (j - i) / 4;
            while (j < size && cls[j] == B_MISSED && p[j] <= slots)
                cls[j++] = B_DATA;
            i = j;
        }
        /* int3 and nop runs at either end of a missed stretch align functions;
         * zeros run to the section's end */
        for (uint32_t i = 0; i < size;) {
            if (cls[i] != B_MISSED) {
                i++;
                continue;
            }
            uint32_t j = i;
            while (j < size && cls[j] == B_MISSED)
                j++;
            uint32_t a = i, b = j;
            while (a < b && (p[a] == 0xcc || p[a] == 0x90))
                cls[a++] = B_PADDING;
            while (b > a && (p[b - 1] == 0xcc || p[b - 1] == 0x90 || (j == size && p[b - 1] == 0)))
                cls[--b] = B_PADDING;
            if (b > a) {
                map_put(&starts, lo + a, (void *)(uintptr_t)(b - a));
                if (b - a >= 16)
                    buf_addf(log, "gap 0x%08x+0x%x: %02x %02x %02x %02x %02x %02x %02x %02x\n", lo + a, b - a, p[a],
                             p[a + 1], p[a + 2], p[a + 3], p[a + 4], p[a + 5], p[a + 6], p[a + 7]);
            }
            i = j;
        }
        for (uint32_t i = 0; i < size; i++) {
            switch (cls[i]) {
            case B_REACHED: c.reached++; break;
            case B_DATA: c.data++; break;
            case B_PADDING: c.padding++; break;
            default: c.missed++; break;
            }
        }
        free(cls);
    }
    /* missed code a pointer in the data sections names: a function the analysis lost */
    for (int s = 0; s < m->pe.nsec; s++) {
        const PESection *sec = &m->pe.sec[s];
        if (sec->flags & (PE_SCN_CODE | PE_SCN_EXEC))
            continue;
        for (uint32_t i = 0; i + 4 <= sec->vsize; i++) {
            uint32_t v;
            if (img_u32(&m->an.img, m->base + sec->rva + i, &v) && map_has(&starts, v)) {
                buf_addf(log, "missed 0x%08x, named at 0x%08x\n", v, m->base + sec->rva + i);
                c.pointed += (uintptr_t)map_get(&starts, v);
                map_del(&starts, v);
            }
        }
    }
    map_free(&starts);
    buf_addf(log, "code bytes: %llu reached, %llu not reached (%llu of them named in data), %llu padding, %llu data\n",
             (unsigned long long)c.reached, (unsigned long long)c.missed, (unsigned long long)c.pointed,
             (unsigned long long)c.padding, (unsigned long long)c.data);
    return c;
}

void recomp_run(const char *game_dir, const char *out_dir, const char *config_dir)
{
    char *list_path = path_join(config_dir, "modules.json");
    Json *list = load_json(list_path);
    const Json *arr = json_get(list, "modules");
    if (!arr || arr->type != J_ARR || !arr->n)
        rc_fatal("%s: needs a non-empty \"modules\" list", list_path);
    size_t nmods = arr->n;
    Module *mods = xcalloc(nmods, sizeof *mods);

    for (size_t i = 0; i < nmods; i++) {
        Module *m = &mods[i];
        const Json *f = json_get(arr->items[i], "file"), *c = json_get(arr->items[i], "config");
        if (!f || f->type != J_STR)
            rc_fatal("%s: module %zu has no \"file\"", list_path, i);
        m->file = xstrdup(f->str);
        const Json *od = json_get(arr->items[i], "on_demand");
        m->on_demand = od && od->type == J_BOOL && od->b;
        const char *slash = strrchr(m->file, '/');
        m->name = xstrdup(slash ? slash + 1 : m->file);
        char *path = resolve(game_dir, m->file);
        if (!read_file(path, &m->raw, &m->raw_size))
            rc_fatal("cannot read %s", path);
        sha256_hex(m->raw, m->raw_size, m->sha);
        if (c && c->type == J_STR) {
            char *cp = path_join(config_dir, c->str);
            m->cfg = load_json(cp);
            const Json *sh = json_get(m->cfg, "sha256");
            if (!sh || sh->type != J_STR || strcmp(sh->str, m->sha))
                rc_fatal("%s is not the file %s describes (sha256 %s)", path, cp, m->sha);
            free(cp);
        }
        char err[256];
        if (!pe_parse(&m->pe, m->raw, m->raw_size, err, sizeof err))
            rc_fatal("%s: %s", path, err);
        m->base = choose_base(mods, i, m);
        m->mem = xmalloc(m->pe.size_of_image);
        if (!pe_map(&m->pe, m->mem, m->base, err, sizeof err))
            rc_fatal("%s: %s", path, err);
        printf("%-20s base 0x%08x size 0x%07x%s sha256 %.16s...\n", m->name, m->base, m->pe.size_of_image,
               m->base != m->pe.image_base ? " (relocated)" : "", m->sha);
        free(path);
    }

    Buf log = {0};
    Map all_funcs = {0};        /* guest address -> 1, over all modules */
    U32Vec all_hooks = {0};     /* patch hook sites, over all modules */
    int total_unimpl = 0;
    uint64_t all_reached = 0, all_missed = 0;
    /* the launcher reads these lines as they come for its bar (module_translate) */
    printf("translating %zu modules\n", nmods);
    fflush(stdout);
    for (size_t i = 0; i < nmods; i++) {
        Module *m = &mods[i];
        U32Vec extra = {0}, noret = {0};
        cfg_list(m->cfg, "extra_entries", &extra);
        cfg_list(m->cfg, "noreturn", &noret);
        an_init(&m->an, m->name, &m->pe, m->mem, m->base);
        an_run(&m->an, extra.v, extra.n, noret.v, noret.n);
        buf_addf(&log, "== %s\n", m->name);
        for (size_t k = 0; k < m->an.nlog; k++)
            buf_addf(&log, "%s\n", m->an.log[k]);
        size_t nrej;
        uint32_t *rej = map_sorted_keys(&m->an.rejected, &nrej);
        for (size_t k = 0; k < nrej; k++)
            buf_addf(&log, "rejected 0x%08x: %s\n", rej[k], (const char *)map_get(&m->an.rejected, rej[k]));
        free(rej);
        prog_init(&m->prog, &m->an, noret.v, noret.n);
        /* "hooks": [{"at": address, "targets": [addresses]}] */
        const Json *hooks = m->cfg ? json_get(m->cfg, "hooks") : NULL;
        if (hooks && hooks->type != J_ARR)
            rc_fatal("%s: config key hooks must be a list", m->name);
        for (size_t h = 0; hooks && h < hooks->n; h++) {
            const Json *at = json_get(hooks->items[h], "at");
            if (!at)
                rc_fatal("%s: hook %zu has no \"at\"", m->name, h);
            U32Vec *targets = xmalloc(sizeof *targets);
            memset(targets, 0, sizeof *targets);
            cfg_list(hooks->items[h], "targets", targets);
            map_put(&m->prog.hooks, cfg_u32(at), targets);
            vec_push(&all_hooks, cfg_u32(at));
        }
        prog_solve(&m->prog, true);
        Coverage cov = code_coverage(m, &log);
        all_reached += cov.reached;
        all_missed += cov.missed;
        printf("%-20s %zu functions, %zu instructions, %.1f%% of the code (%.1f KiB not reached), %zu jump tables\n",
               m->name, m->prog.nentries, m->an.insns.n,
               cov.reached + cov.missed ? 100.0 * (double)cov.reached / (double)(cov.reached + cov.missed) : 0.0,
               (double)cov.missed / 1024.0, m->an.tables.n);
        fflush(stdout);
        for (size_t k = 0; k < m->prog.nentries; k++) {
            if (map_has(&all_funcs, m->prog.sorted_entries[k]))
                rc_fatal("function 0x%08x is in two modules", m->prog.sorted_entries[k]);
            SET_ADD(&all_funcs, m->prog.sorted_entries[k]);
        }
        U32Vec hot = {0};
        cfg_list(m->cfg, "hot", &hot);
        for (size_t k = 0; k < hot.n; k++) {
            if (hot.v[k] < m->base || hot.v[k] - m->base >= m->pe.size_of_image || !map_has(&all_funcs, hot.v[k]))
                rc_fatal("%s: hot function 0x%08x is no function start", m->name, hot.v[k]);
            SET_ADD(&m->hot, hot.v[k]);
        }
        free(hot.v);
        free(extra.v);
        free(noret.v);
    }

#ifdef _WIN32
    mkdir(out_dir);
#else
    mkdir(out_dir, 0777);
#endif

    size_t nfuncs;
    uint32_t *funcs = map_sorted_keys(&all_funcs, &nfuncs);

    Buf b = {0};
    buf_add(&b, "/* Generated by recomp from the player's game files. Do not commit. */\n"
                "#include \"cpu.h\"\n\n"
                "/* The game's function f_X is f_X_orig with f_X as a weak alias, so a patch\n"
                " * that defines f_X replaces it everywhere. TinyCC takes an alias only\n"
                " * after the function it names (GAME_ALIAS follows each body). The hot module\n"
                " * (gcc) has only f_X_orig: TinyCC's stubs.c makes f_X. */\n"
                "#if defined(S4R_HOT_MODULE)\n"
                "#define GAME_FN(f) void f##_orig(void);\n"
                "#define GAME_ALIAS(f)\n"
                "#elif defined(__TINYC__)\n"
                "#define GAME_FN(f) void f##_orig(void); void f(void);\n"
                "#define GAME_ALIAS(f) void f(void) __attribute__((weak, alias(#f \"_orig\")));\n"
                "#else\n"
                "#define GAME_FN(f) void f##_orig(void); \\\n"
                "    void f(void) __attribute__((weak, alias(#f \"_orig\")));\n"
                "#define GAME_ALIAS(f)\n"
                "#endif\n");
    for (size_t i = 0; i < nfuncs; i++)
        buf_addf(&b, "void f_%08x(void);\n", funcs[i]);
    write_text(out_dir, "funcs.h", &b);

    /* A jump into another function runs it without a shadow-stack entry, so the profiler
     * counts its time for the hot function that jumped: such targets are hot as well. */
    size_t hot_by_jump = 0;
    for (size_t i = 0; i < nmods; i++) {
        Module *m = &mods[i];
        size_t nw;
        uint32_t *work = map_sorted_keys(&m->hot, &nw);
        U32Vec queue = {0};
        for (size_t k = 0; k < nw; k++)
            vec_push(&queue, work[k]);
        free(work);
        for (size_t q = 0; q < queue.n; q++) {
            int unimpl = 0;
            const char *code = prog_generate(&m->prog, queue.v[q], &unimpl);
            for (const char *p = code; (p = strstr(p, "{ f_")); p += 4) {
                char *e;
                uint32_t t = (uint32_t)strtoul(p + 4, &e, 16);
                if (e == p + 12 && !strncmp(e, "(); return; }", 13) && map_has(&m->prog.entries, t)
                    && !map_has(&m->hot, t)) {
                    SET_ADD(&m->hot, t);
                    vec_push(&queue, t);
                    hot_by_jump++;
                }
            }
            arena_reset();
        }
        free(queue.v);
    }

    size_t nfiles = 0, nhotfiles = 0;
    char *hot_dir = path_join(out_dir, "hot");
#ifdef _WIN32
    mkdir(hot_dir);
#else
    mkdir(hot_dir, 0777);
#endif
    Map hot_called = {0};       /* game functions the hot code calls */
    U32Vec hot_all = {0};
    for (size_t i = 0; i < nmods; i++) {
        Module *m = &mods[i];
        U32Vec cold = {0}, hot = {0};
        for (size_t k = 0; k < m->prog.nentries; k++)
            vec_push(map_has(&m->hot, m->prog.sorted_entries[k]) ? &hot : &cold, m->prog.sorted_entries[k]);
        for (int h = 0; h < 2; h++) {
            U32Vec *set = h ? &hot : &cold;
            size_t per = h ? HOT_PER_FILE : FUNCS_PER_FILE;
            for (size_t k = 0; k < set->n; k += per) {
                size_t end = k + per < set->n ? k + per : set->n;
                buf_addf(&b, "/* %s, generated by recomp. Do not commit. */\n#include \"funcs.h\"\n", m->name);
                if (h)
                    buf_add(&b, "#ifdef S4R_HOT_MODULE\n#include \"calls.h\"\n#endif\n");
                for (size_t j = k; j < end; j++)
                    buf_addf(&b, "GAME_FN(f_%08x)\n", set->v[j]);
                for (size_t j = k; j < end; j++) {
                    int unimpl = 0;
                    char *code = prog_generate(&m->prog, set->v[j], &unimpl);
                    total_unimpl += unimpl;
                    /* every f_XXXXXXXX the code names, but not the f_XXXXXXXX_orig it defines */
                    for (const char *p = code; h && (p = strstr(p, "f_")); p += 2) {
                        char *e;
                        unsigned long a = strtoul(p + 2, &e, 16);
                        if (e == p + 10 && *e != '_' && (p == code || p[-1] == ' ' || p[-1] == '(' || p[-1] == ','))
                            SET_ADD(&hot_called, (uint32_t)a);
                    }
                    buf_addf(&b, "\n%s\nGAME_ALIAS(f_%08x)\n", code, set->v[j]);
                    arena_reset();
                }
                char name[32];
                snprintf(name, sizeof name, "code_%03zu.c", h ? nhotfiles++ : nfiles++);
                write_text(h ? hot_dir : out_dir, name, &b);
            }
        }
        for (size_t k = 0; k < hot.n; k++)
            vec_push(&hot_all, hot.v[k]);
        free(cold.v);
        free(hot.v);
        /* a hook at an address no translated instruction starts at would
         * leave its patch without effect */
        size_t nh;
        uint32_t *hs = map_sorted_keys(&m->prog.hooks, &nh);
        for (size_t h = 0; h < nh; h++)
            if (!map_has(&m->prog.hooks_done, hs[h]))
                rc_fatal("%s: hook at 0x%08x: no translated instruction starts there", m->name, hs[h]);
        free(hs);
    }
    /* code files left over from a larger earlier run would still be built */
    for (int h = 0; h < 2; h++)
        for (size_t k = h ? nhotfiles : nfiles;; k++) {
            char name[32];
            snprintf(name, sizeof name, "code_%03zu.c", k);
            char *p = path_join(h ? hot_dir : out_dir, name);
            int gone = remove(p);
            free(p);
            if (gone)
                break;
        }

    /* The hot module calls every game function through a slot the runtime fills once
     * TinyCC has linked the rest, so patches and TinyCC's code are reached as linked. */
    size_t ncalled;
    uint32_t *called = map_sorted_keys(&hot_called, &ncalled);
    buf_add(&b, "/* Generated by recomp. Do not commit. */\n");
    for (size_t i = 0; i < ncalled; i++)
        buf_addf(&b, "extern void (*hot_f_%08x)(void);\n#define f_%08x (*hot_f_%08x)\n", called[i], called[i],
                 called[i]);
    write_text(hot_dir, "calls.h", &b);
    buf_add(&b, "/* The hot module's tables (module.h), generated by recomp. Do not commit. */\n"
                "#include \"module.h\"\n\n");
    for (size_t i = 0; i < hot_all.n; i++)
        buf_addf(&b, "void f_%08x_orig(void);\n", hot_all.v[i]);
    for (size_t i = 0; i < ncalled; i++)
        buf_addf(&b, "void (*hot_f_%08x)(void);\n", called[i]);
    buf_add(&b, "static const FuncEntry funcs[] = {\n");
    for (size_t i = 0; i < hot_all.n; i++)
        buf_addf(&b, "    {0x%08xu, f_%08x_orig},\n", hot_all.v[i], hot_all.v[i]);
    buf_add(&b, "    {0, 0}};\nstatic const HotSlot slots[] = {\n");
    for (size_t i = 0; i < ncalled; i++)
        buf_addf(&b, "    {0x%08xu, &hot_f_%08x},\n", called[i], called[i]);
    buf_addf(&b, "    {0, 0}};\nHOT_EXPORT const HotModule hot_module_def = {funcs, %zu, slots, %zu};\n", hot_all.n,
             ncalled);
    buf_add(&b, "\n#ifdef _WIN32\n/* linked without the C library's start code */\n"
                "int __stdcall DllMainCRTStartup(void *dll, unsigned reason, void *reserved)\n"
                "{\n    (void)dll;\n    (void)reason;\n    (void)reserved;\n    return 1;\n}\n#endif\n");
    write_text(hot_dir, "link.c", &b);
    /* TinyCC's side when the module is in use: f_X for each hot function, weak so a patch wins */
    buf_add(&b, "/* Generated by recomp. Do not commit. */\n#include \"funcs.h\"\n\n");
    for (size_t i = 0; i < hot_all.n; i++)
        buf_addf(&b, "void f_%08x_orig(void);\nvoid f_%08x(void) __attribute__((weak));\n"
                     "void f_%08x(void) { f_%08x_orig(); }\n",
                 hot_all.v[i], hot_all.v[i], hot_all.v[i], hot_all.v[i]);
    write_text(hot_dir, "stubs.c", &b);
    size_t hot_count = hot_all.n;
    free(called);
    free(hot_all.v);
    free(hot_dir);

    buf_add(&b, "/* Generated by recomp. Do not commit. */\n#include \"funcs.h\"\n#include \"module.h\"\n\n"
                "const FuncEntry gen_functable_def[] = {\n");
    for (size_t i = 0; i < nfuncs; i++)
        buf_addf(&b, "    {0x%08xu, f_%08x},\n", funcs[i], funcs[i]);
    buf_addf(&b, "};\nconst size_t gen_nfuncs_def = %zu;\n", nfuncs);
    /* the hook sites, so the runtime can refuse a patch hook the configs
     * do not have (the 0 keeps the array from being empty) */
    buf_add(&b, "const uint32_t gen_hooks_def[] = {");
    for (size_t i = 0; i < all_hooks.n; i++)
        buf_addf(&b, "0x%08xu, ", all_hooks.v[i]);
    buf_addf(&b, "0};\nconst size_t gen_nhooks_def = %zu;\n", all_hooks.n);
    write_text(out_dir, "functable.c", &b);

    buf_add(&b, "/* Generated by recomp. Do not commit. */\n#include \"module.h\"\n\n"
                "const ModuleInfo gen_modules_def[] = {\n");
    for (size_t i = 0; i < nmods; i++) {
        Module *m = &mods[i];
        buf_addf(&b, "    {%s, %s, \"%s\", 0x%08xu, 0x%08xu, 0x%08xu, %d, %d},\n", c_string(m->name),
                 c_string(m->file), m->sha, m->base, m->pe.size_of_image,
                 m->pe.entry_rva ? m->base + m->pe.entry_rva : 0, m->pe.is_dll, m->on_demand);
    }
    buf_addf(&b, "};\nconst size_t gen_nmodules_def = %zu;\n", nmods);
    write_text(out_dir, "modules.c", &b);
    write_text(out_dir, "analysis.log", &log);

    printf("%zu functions in %zu files, %zu of them hot (%zu by jumps) in %zu files, %d untranslated instructions "
           "(rt_unimpl), %.1f%% of the code\n",
           nfuncs, nfiles + nhotfiles, hot_count, hot_by_jump, nhotfiles, total_unimpl,
           all_reached + all_missed ? 100.0 * (double)all_reached / (double)(all_reached + all_missed) : 0.0);
    free(funcs);
}
