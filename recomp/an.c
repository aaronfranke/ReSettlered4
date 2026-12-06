/* x86-32 decoding and control-flow analysis of one PE module: which bytes
 * are reachable code, where functions start, jump tables.
 *
 * The method is ReSettlered II's: recursive descent from certain seeds (the
 * entry point, exports, the config's extra entries), then speculative
 * exploration of every candidate code pointer, kept only when every path
 * from it decodes cleanly. DLLs have base relocations, which mark every
 * absolute address in them like the LE fixups did. S4_Main.exe has none, so
 * there candidates come from aligned dwords in the data sections that point
 * into code (vtables, callback tables) and from immediates in known code. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <capstone/capstone.h>

#include "recomp.h"

static const char *const JCC[] = {"jo", "jno", "jb", "jae", "je", "jne", "jbe", "ja", "js", "jns",
                                  "jp", "jnp", "jl", "jge", "jle", "jg", NULL};
static const char *const LOOPS[] = {"loop", "loope", "loopne", "jecxz", "jcxz", NULL};
/* Instructions VC6 never emits and the shipped libraries do not use where
 * a speculative entry point is checked. Hitting one there means data.
 * femms is not among them: mp3dec.asi has 3DNow! versions of its
 * transforms next to the x87 ones. They decode, become rt_unimpl, and
 * never run, since the cpuid the runtime reports has no 3DNow!. */
static const char *const JUNK[] = {"arpl", "bound", "into", "insb", "insw", "insd", "outsb", "outsw",
                                   "outsd", "clts", "salc", "int1", "icebp", "ud2", "fisttp",
                                   "sldt", "sidt", "aaa", "aas", "daa", "das", "xlatb", "hlt",
                                   "cmc", "lds", "les", "lfs", "lgs", "lss", "verr", "lar", "lsl",
                                   "in", "out", "cli", "sti", "iretd", "iret", "retf", "ljmp", "lcall",
                                   "enter", "int", "wait", NULL};

/* Imports that never return: the analysis must not decode the bytes after
 * a call to them, which are often padding or the next function.
 * RaiseException is not one: it returns when a handler continues the
 * exception (Miles names its threads with the debugger exception
 * 0x406d1388 and goes on), and the SDK does not declare it noreturn, so
 * the compiler always put real code after the call. */
static const char *const NORETURN_IMPORTS[] = {"ExitProcess", "ExitThread", "_exit", "exit",
                                               "abort", "_CxxThrowException", "longjmp", "_amsg_exit",
                                               "FatalAppExitA", "?terminate@@YAXXZ", NULL};

static bool in_list(const char *const *list, const char *s)
{
    for (; *list; list++)
        if (!strcmp(*list, s))
            return true;
    return false;
}

bool is_jcc(const char *mn) { return in_list(JCC, mn); }
bool is_loop(const char *mn) { return in_list(LOOPS, mn); }

static Insn none_insn;          /* decode cache entry for "not decodable" */
#define NONE_INSN (&none_insn)

void an_log(Analyzer *an, const char *fmt, ...)
{
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (an->nlog == an->caplog) {
        an->caplog = an->caplog ? an->caplog * 2 : 64;
        an->log = xrealloc(an->log, an->caplog * sizeof *an->log);
    }
    an->log[an->nlog++] = xstrdup(buf);
}

/* ---- image ---- */

static bool img_has(const Image *img, uint32_t a)
{
    return a >= img->base && a - img->base < img->size;
}

bool img_is_code(const Image *img, uint32_t a)
{
    if (!img_has(img, a))
        return false;
    const PESection *s = pe_section_at(img->pe, a - img->base);
    return s && (s->flags & (PE_SCN_CODE | PE_SCN_EXEC));
}

static size_t img_bytes(const Image *img, uint32_t a, uint8_t *out, size_t n)
{
    if (!img_has(img, a))
        return 0;
    uint32_t off = a - img->base;
    if (n > img->size - off)
        n = img->size - off;
    memcpy(out, img->mem + off, n);
    return n;
}

bool img_u32(const Image *img, uint32_t a, uint32_t *v)
{
    uint8_t b[4];
    if (img_bytes(img, a, b, 4) != 4)
        return false;
    *v = (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24;
    return true;
}

/* a relocation not fully inside [a, e) but overlapping it */
static bool img_straddles(const Image *img, uint32_t a, uint32_t e)
{
    if (!img->relocs)
        return false;
    for (uint32_t s = a - 3; s != e; s++)
        if (map_has(&img->fixup_at, s) && (s < a || s + 4 > e))
            return true;
    return false;
}

static int cmp_u32(const void *a, const void *b)
{
    uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return x < y ? -1 : x > y;
}

static void image_init(Image *img, const char *name, PEFile *pe, const uint8_t *mem, uint32_t base)
{
    memset(img, 0, sizeof *img);
    img->name = name;
    img->pe = pe;
    img->base = base;
    img->size = pe->size_of_image;
    img->mem = mem;
    img->relocs = pe->has_reloc_dir;
    for (size_t i = 0; i < pe->nrelocs; i++)
        SET_ADD(&img->fixup_at, base + pe->relocs[i]);
    for (size_t i = 0; i < pe->nimp; i++)
        map_put(&img->iat, base + pe->imp[i].iat_rva, &pe->imp[i]);
    /* runs of >= 3 consecutive relocated dwords inside code that point into
     * code are tables (switch tables live in .text with VC6) */
    size_t n = 0, k = 0;
    uint32_t *srcs = xmalloc((pe->nrelocs + 1) * sizeof *srcs);
    for (size_t i = 0; i < pe->nrelocs; i++) {
        uint32_t a = base + pe->relocs[i], v;
        if (img_is_code(img, a) && img_u32(img, a, &v) && img_is_code(img, v))
            srcs[n++] = a;
    }
    qsort(srcs, n, sizeof *srcs, cmp_u32);
    while (k < n) {
        size_t j = k;
        while (j + 1 < n && srcs[j + 1] == srcs[j] + 4)
            j++;
        if (j - k + 1 >= 3)
            for (uint32_t a = srcs[k]; a < srcs[j] + 4; a++)
                SET_ADD(&img->table_bytes, a);
        k = j + 1;
    }
    free(srcs);
}

const PEImport *an_iat_import(const Analyzer *an, const Insn *ins)
{
    if (!ins->nops || ins->ops[0].kind != OP_MEM)
        return NULL;
    const Operand *o = &ins->ops[0];
    if (o->base || o->index || (o->seg && strcmp(o->seg, "ds")))
        return NULL;
    return map_get(&an->img.iat, o->disp);
}

bool an_call_noreturn(const Analyzer *an, const Insn *ins)
{
    const PEImport *im = an_iat_import(an, ins);
    return im && im->name && in_list(NORETURN_IMPORTS, im->name);
}

/* ---- decoding ---- */

static const char *seg_name(x86_reg r)
{
    switch (r) {
    case X86_REG_ES: return "es";
    case X86_REG_CS: return "cs";
    case X86_REG_SS: return "ss";
    case X86_REG_DS: return "ds";
    case X86_REG_FS: return "fs";
    case X86_REG_GS: return "gs";
    default: return NULL;
    }
}

static const char *prefix_seg(uint8_t p)
{
    switch (p) {
    case 0x26: return "es";
    case 0x2e: return "cs";
    case 0x36: return "ss";
    case 0x3e: return "ds";
    case 0x64: return "fs";
    case 0x65: return "gs";
    default: return NULL;
    }
}

static Insn *make_insn(Analyzer *an, const cs_insn *ci)
{
    const cs_x86 *x = &ci->detail->x86;
    Insn *ins = xcalloc(1, sizeof *ins);
    ins->addr = (uint32_t)ci->address;
    ins->size = ci->size;
    /* the mnemonic's last word; rep/lock prefixes before it */
    char words[8][32];
    int nw = 0;
    for (const char *p = ci->mnemonic; *p && nw < 8;) {
        while (*p == ' ' || *p == '\t')
            p++;
        if (!*p)
            break;
        int l = 0;
        while (*p && *p != ' ' && *p != '\t' && l < 31)
            words[nw][l++] = *p++;
        words[nw++][l] = 0;
    }
    for (int i = 0; i + 1 < nw; i++) {
        if (!strcmp(words[i], "rep") || !strcmp(words[i], "repe") || !strcmp(words[i], "repz"))
            ins->rep = REP_REP;
        else if (!strcmp(words[i], "repne") || !strcmp(words[i], "repnz"))
            ins->rep = REP_REPNE;
        else if (!strcmp(words[i], "lock"))
            ins->lock = true;
    }
    strcpy(ins->mn, nw ? words[nw - 1] : "");
    memcpy(ins->raw, ci->bytes, ci->size < 16 ? ci->size : 16);
    char text[256];
    snprintf(text, sizeof text, "%s %s", ci->mnemonic, ci->op_str);
    char *s = text, *e = text + strlen(text);
    while (*s == ' ' || *s == '\t' || *s == '\n')
        s++;
    while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\n'))
        *--e = 0;
    /* the text goes into a C comment */
    for (char *c = s; *c; c++)
        if (c[0] == '*' && c[1] == '/')
            c[1] = '|';
    ins->text = xstrdup(s);
    ins->op16 = x->prefix[2] == 0x66;
    ins->ad16 = x->prefix[3] == 0x67;
    ins->segovr = prefix_seg(x->prefix[1]);
    ins->nops = x->op_count < 8 ? x->op_count : 8;
    for (int i = 0; i < ins->nops; i++) {
        const cs_x86_op *op = &x->operands[i];
        Operand *o = &ins->ops[i];
        o->size = op->size;
        if (op->type == X86_OP_REG) {
            o->kind = OP_REG;
            o->reg = cs_reg_name(an->md, op->reg);
        } else if (op->type == X86_OP_IMM) {
            o->kind = OP_IMM;
            o->imm = (uint32_t)op->imm;
        } else if (op->type == X86_OP_MEM) {
            o->kind = OP_MEM;
            o->seg = seg_name(op->mem.segment);
            o->base = op->mem.base ? cs_reg_name(an->md, op->mem.base) : NULL;
            o->index = op->mem.index ? cs_reg_name(an->md, op->mem.index) : NULL;
            o->scale = op->mem.scale;
            o->disp = (uint32_t)op->mem.disp;
        } else {
            o->kind = OP_OTHER;
        }
    }
    return ins;
}

static Insn *decode(Analyzer *an, uint32_t a)
{
    Insn *c = map_get(&an->decode_cache, a);
    if (c)
        return c == NONE_INSN ? NULL : c;
    Insn *r = NULL;
    if (img_is_code(&an->img, a)) {
        uint8_t b[16];
        size_t n = img_bytes(&an->img, a, b, 16);
        cs_insn *ci;
        if (n && cs_disasm(an->md, b, n, a, 1, &ci) == 1) {
            r = make_insn(an, ci);
            cs_free(ci, 1);
        }
    }
    map_put(&an->decode_cache, a, r ? r : NONE_INSN);
    return r;
}

static const char *reg32(const char *r)
{
    static const char *const m[][2] = {
        {"al", "eax"}, {"ah", "eax"}, {"ax", "eax"}, {"bl", "ebx"}, {"bh", "ebx"}, {"bx", "ebx"},
        {"cl", "ecx"}, {"ch", "ecx"}, {"cx", "ecx"}, {"dl", "edx"}, {"dh", "edx"}, {"dx", "edx"},
        {"si", "esi"}, {"di", "edi"}, {"bp", "ebp"}, {"sp", "esp"}};
    for (size_t i = 0; i < sizeof m / sizeof m[0]; i++)
        if (!strcmp(m[i][0], r))
            return m[i][1];
    return r;
}

void an_init(Analyzer *an, const char *name, PEFile *pe, const uint8_t *mem, uint32_t base)
{
    memset(an, 0, sizeof *an);
    image_init(&an->img, name, pe, mem, base);
    csh h;
    if (cs_open(CS_ARCH_X86, CS_MODE_32, &h) != CS_ERR_OK)
        rc_fatal("cannot start capstone");
    cs_option(h, CS_OPT_DETAIL, CS_OPT_ON);
    an->md = h;
}

/* ---- exploration ---- */

typedef struct {
    bool ok;
    char reason[320];
    Map new_insns, nfuncs, ntables, ncall;
} Explore;

static Insn *known(const Analyzer *an, const Explore *x, uint32_t a)
{
    Insn *i = map_get(&x->new_insns, a);
    return i ? i : map_get(&an->insns, a);
}

static bool in_tables(const Map *tables, uint32_t a)
{
    for (size_t i = 0; i < tables->cap; i++) {
        if (tables->state[i] != 1)
            continue;
        const Table *t = tables->vals[i];
        uint32_t k = tables->keys[i];
        uint64_t start = (uint64_t)k + 4 * t->first - 4 * (uint64_t)t->below;
        if (start <= a && a < start + 4 * t->n)
            return true;
    }
    return false;
}

static bool in_data(const Analyzer *an, uint32_t a, const Map *extra)
{
    if (map_has(&an->img.table_bytes, a))
        return true;
    if (in_tables(&an->tables, a) || in_tables(&an->call_tables, a))
        return true;
    return extra && in_tables(extra, a);
}

static bool has_fixup_in(const Analyzer *an, const Insn *ins)
{
    for (int k = 0; k < ins->size; k++)
        if (map_has(&an->img.fixup_at, ins->addr + (uint32_t)k))
            return true;
    return false;
}

/* An absolute memory operand must name this image (its globals), and in a
 * module with relocations the address must carry one. fs: and gs: are the
 * thread information block. */
static bool bad_abs(const Analyzer *an, const Insn *ins)
{
    for (int i = 0; i < ins->nops; i++) {
        const Operand *o = &ins->ops[i];
        if (o->kind != OP_MEM || o->base || o->index)
            continue;
        if (o->seg && (!strcmp(o->seg, "fs") || !strcmp(o->seg, "gs")))
            continue;
        if (!img_has(&an->img, o->disp))
            return true;
        if (an->img.relocs && !has_fixup_in(an, ins))
            return true;
    }
    return false;
}

/* Is there an x87 instruction among the n instructions that run straight
 * into addr? */
static bool after_x87(const Analyzer *an, const Explore *x, uint32_t addr, int n)
{
    while (n-- > 0) {
        const Insn *p = NULL;
        for (uint32_t k = 1; k < 16 && !p; k++) {
            const Insn *q = known(an, x, addr - k);
            if (q && INSN_END(q) == addr)
                p = q;
        }
        if (!p)
            return false;
        if (p->mn[0] == 'f')
            return true;
        addr = p->addr;
    }
    return false;
}

static bool looks_junk(const Analyzer *an, const Explore *x, const Insn *ins)
{
    /* wait belongs to x87 code: fstcw and fstsw are wait plus the store,
     * and the CRT's FPU exception helpers (statically linked into the
     * Miles plugins) put a wait a few instructions after a store to raise
     * what is pending, then classify the status word with xlat through a
     * table. A wait or xlat far from any x87 instruction stays suspicious. */
    if (!strcmp(ins->mn, "wait")) {
        uint8_t next;
        if (img_bytes(&an->img, ins->addr + 1, &next, 1) == 1 && ((next >= 0xd8 && next <= 0xdf) || next == 0x9b))
            return false;
        if (after_x87(an, x, ins->addr, 4))
            return false;
    }
    if (!strcmp(ins->mn, "xlatb") && after_x87(an, x, ins->addr, 10))
        return false;
    if (in_list(JUNK, ins->mn))
        return true;
    if (ins->mn[0] == '.' || !strcmp(ins->mn, "(bad)"))
        return true;
    if (ins->ad16)
        return true;
    if (ins->segovr && !strcmp(ins->segovr, "cs")) {
        /* hand-written Miles mixer code calls through a table in its code
         * section as cs:[eax*4+table]; cs is flat like ds, so the prefix
         * changes nothing. Elsewhere it is a sign of decoding data. */
        for (int i = 0; i < ins->nops; i++)
            if (ins->ops[i].kind == OP_MEM && img_has(&an->img, ins->ops[i].disp))
                return false;
        return true;
    }
    if (ins->segovr && strcmp(ins->segovr, "fs"))
        return true;
    return false;
}

static bool overlaps(const Analyzer *an, const Explore *x, const Insn *ins)
{
    for (uint32_t k = 1; k < 16; k++) {
        Insn *p = known(an, x, ins->addr - k);
        if (p && INSN_END(p) > ins->addr)
            return true;
    }
    for (int k = 1; k < ins->size; k++)
        if (map_has(&x->new_insns, ins->addr + (uint32_t)k) || map_has(&an->insns, ins->addr + (uint32_t)k))
            return true;
    return false;
}

static bool branch_target(const Insn *ins, uint32_t *t)
{
    if (ins->nops && ins->ops[0].kind == OP_IMM) {
        *t = ins->ops[0].imm;
        return true;
    }
    return false;
}

static int prev_insns(const Analyzer *an, const Explore *x, uint32_t a, int count, Insn **res)
{
    int n = 0;
    uint32_t cur = a;
    for (int c = 0; c < count; c++) {
        Insn *found = NULL;
        for (uint32_t k = 1; k < 16; k++) {
            Insn *p = known(an, x, cur - k);
            if (p && INSN_END(p) == cur) {
                found = p;
                break;
            }
        }
        if (!found)
            break;
        res[n++] = found;
        cur = found->addr;
    }
    return n;
}

/* A table slot holding a code address: relocated in a module that has
 * relocations, any dword pointing into code otherwise. */
static bool code_slot(const Analyzer *an, uint32_t ea, uint32_t *target)
{
    if (an->img.relocs && !map_has(&an->img.fixup_at, ea))
        return false;
    return img_u32(&an->img, ea, target) && img_is_code(&an->img, *target);
}

/* jmp/call [reg*4 + table] or [reg + table]. VC6 switches look like
 *     cmp eax, N ; ja default ; jmp [eax*4 + table]
 * sometimes with a byte table in between (movzx eax, byte [eax + bytes]),
 * in which case the bound is the byte table's and the jump table ends where
 * its slots stop pointing into code. */
static Table *find_table(Analyzer *an, const Explore *x, const Insn *ins, uint32_t *tbl_out)
{
    if (!ins->nops || ins->ops[0].kind != OP_MEM)
        return NULL;
    const Operand *op = &ins->ops[0];
    const char *regs[2];
    int nregs = 0;
    if (op->base)
        regs[nregs++] = op->base;
    if (op->index)
        regs[nregs++] = op->index;
    if (nregs != 1)
        return NULL;
    uint32_t tbl = op->disp, t0;
    /* Slot 0 may be unused and hold anything: MSVCRT's memmove indexes its
     * alignment table with 1..3 only. */
    uint32_t first = 0;
    if (img_has(&an->img, tbl) && !code_slot(an, tbl, &t0) && code_slot(an, tbl + 4, &t0) &&
        code_slot(an, tbl + 8, &t0))
        first = 1;
    if (!img_has(&an->img, tbl) || !code_slot(an, tbl + 4 * first, &t0))
        return NULL;
    const char *idx = regs[0];
    bool have_bound = false, negated = false;
    int64_t bound = 0;
    if (op->index && op->scale == 4) {
        Insn *prev[6];
        int np = prev_insns(an, x, ins->addr, 6, prev);
        for (int i = 0; i < np; i++) {
            Insn *p = prev[i];
            /* cmp reg, N ; jae ... ; neg reg ; jmp [reg*4 + end]: the slots
             * run from end - 4 * (N - 1) up to end (MSVCRT's memmove
             * copies its last dwords this way, 0x7800584b) */
            if (i == 0 && !strcmp(p->mn, "neg") && p->ops[0].kind == OP_REG &&
                !strcmp(reg32(p->ops[0].reg), reg32(idx))) {
                negated = true;
                continue;
            }
            if (!strcmp(p->mn, "movzx") && p->ops[0].kind == OP_REG && !strcmp(reg32(p->ops[0].reg), reg32(idx)))
                break;          /* index comes from a byte table: no bound here */
            if (!strcmp(p->mn, "cmp") && p->ops[0].kind == OP_REG && p->ops[1].kind == OP_IMM &&
                !strcmp(reg32(p->ops[0].reg), reg32(idx))) {
                have_bound = true;
                bound = p->ops[1].imm;
                Insn *nxt = known(an, x, INSN_END(p));
                if (!nxt)
                    nxt = decode(an, INSN_END(p));
                if (nxt && !strcmp(nxt->mn, "jae"))
                    bound -= 1;
                break;
            }
        }
    }
    U32Vec targets = {0};
    if (negated) {
        if (!have_bound || bound < 0 || bound > 64)
            return NULL;
        for (int64_t n = -bound; n <= 0; n++) {
            uint32_t v;
            if (!code_slot(an, tbl + (uint32_t)(4 * n), &v)) {
                free(targets.v);
                return NULL;
            }
            vec_push(&targets, v);
        }
        Table *t = xcalloc(1, sizeof *t);
        t->targets = targets.v;
        t->n = targets.n;
        t->below = (uint32_t)bound;
        *tbl_out = tbl;
        return t;
    }
    for (int64_t n = first; n < 4096; n++) {
        uint32_t ea = tbl + (uint32_t)(4 * n), v;
        if (have_bound && n > bound)
            break;
        if (n > 0 && (map_has(&an->insns, ea) || map_has(&x->new_insns, ea) || map_has(&an->tables, ea) ||
                      map_has(&an->call_tables, ea)))
            break;
        if (!code_slot(an, ea, &v))
            break;
        vec_push(&targets, v);
    }
    if (!targets.n)
        return NULL;
    Table *t = xcalloc(1, sizeof *t);
    t->targets = targets.v;
    t->n = targets.n;
    t->first = first;
    *tbl_out = tbl;
    return t;
}

static void explore_free(Explore *x)
{
    map_free(&x->new_insns);
    map_free(&x->nfuncs);
    map_free(&x->ntables);
    map_free(&x->ncall);
}

#define FAIL(...) do { snprintf(x->reason, sizeof x->reason, __VA_ARGS__); x->ok = false; \
    free(stack.v); map_free(&seen); return; } while (0)

/* Recursive descent from seeds. speculative: fail instead of warning on
 * anything that is not code; strict: also fail on rare instructions. */
static void explore(Analyzer *an, const uint32_t *seeds, size_t nseeds, bool speculative, bool strict, Explore *x)
{
    memset(x, 0, sizeof *x);
    x->ok = true;
    U32Vec stack = {0};
    Map seen = {0};
    for (size_t i = 0; i < nseeds; i++) {
        vec_push(&stack, seeds[i]);
        SET_ADD(&x->nfuncs, seeds[i]);
    }
    while (stack.n) {
        uint32_t a = stack.v[--stack.n];
        for (;;) {
            if (map_has(&seen, a) || map_has(&an->insns, a))
                break;
            if (in_data(an, a, &x->ntables)) {
                if (speculative)
                    FAIL("runs into data at 0x%x", a);
                an_log(an, "warning: control flow into data at 0x%x", a);
                break;
            }
            Insn *ins = decode(an, a);
            if (!ins) {
                if (speculative)
                    FAIL("undecodable at 0x%x", a);
                an_log(an, "warning: undecodable instruction at 0x%x", a);
                break;
            }
            if (img_straddles(&an->img, ins->addr, INSN_END(ins)) || bad_abs(an, ins)) {
                if (speculative)
                    FAIL("misdecode %08x: %s", ins->addr, ins->text);
                an_log(an, "warning: misdecoded instruction at 0x%x (%s); path stopped", a, ins->text);
                break;
            }
            if (overlaps(an, x, ins)) {
                if (speculative)
                    FAIL("overlap at 0x%x", a);
                an_log(an, "warning: overlapping instruction at 0x%x", a);
            }
            if (speculative && strict && looks_junk(an, x, ins))
                FAIL("junk %08x: %s", ins->addr, ins->text);
            SET_ADD(&seen, a);
            map_put(&x->new_insns, a, ins);
            const char *mn = ins->mn;
            uint32_t t = 0;
            if (!strcmp(mn, "jmp")) {
                if (branch_target(ins, &t)) {
                    if (!img_is_code(&an->img, t)) {
                        if (speculative)
                            FAIL("jmp outside code %08x: %s", ins->addr, ins->text);
                    } else {
                        vec_push(&stack, t);
                    }
                } else {
                    uint32_t tbl;
                    Table *tb = find_table(an, x, ins, &tbl);
                    if (tb) {
                        map_put(&x->ntables, tbl, tb);
                        for (size_t i = 0; i < tb->n; i++)
                            vec_push(&stack, tb->targets[i]);
                    }
                }
                break;
            }
            if (is_jcc(mn) || is_loop(mn)) {
                if (!branch_target(ins, &t) || !img_is_code(&an->img, t)) {
                    if (speculative)
                        FAIL("bad branch %08x: %s", ins->addr, ins->text);
                } else {
                    vec_push(&stack, t);
                }
                a = INSN_END(ins);
                continue;
            }
            if (!strcmp(mn, "call")) {
                bool have_t = branch_target(ins, &t);
                if (have_t) {
                    if (!img_is_code(&an->img, t)) {
                        if (speculative)
                            FAIL("call outside code %08x: %s", ins->addr, ins->text);
                    } else {
                        SET_ADD(&x->nfuncs, t);
                        vec_push(&stack, t);
                    }
                } else if (an_call_noreturn(an, ins)) {
                    break;
                } else {
                    uint32_t tbl;
                    Table *tb = find_table(an, x, ins, &tbl);
                    if (tb) {
                        map_put(&x->ncall, tbl, tb);
                        for (size_t i = 0; i < tb->n; i++) {
                            SET_ADD(&x->nfuncs, tb->targets[i]);
                            vec_push(&stack, tb->targets[i]);
                        }
                    }
                }
                if (have_t && map_has(&an->noreturn, t))
                    break;
                a = INSN_END(ins);
                continue;
            }
            if (!strcmp(mn, "ret") || !strcmp(mn, "retf") || !strcmp(mn, "iretd") || !strcmp(mn, "iret") ||
                !strcmp(mn, "hlt") || !strcmp(mn, "ud2") || !strcmp(mn, "int3") || !strcmp(mn, "ljmp"))
                break;
            a = INSN_END(ins);
        }
    }
    free(stack.v);
    map_free(&seen);
}

static void merge_map(Map *dst, const Map *src)
{
    for (size_t i = 0; i < src->cap; i++)
        if (src->state[i] == 1)
            map_put(dst, src->keys[i], src->vals[i]);
}

static void merge(Analyzer *an, Explore *x)
{
    merge_map(&an->insns, &x->new_insns);
    merge_map(&an->funcs, &x->nfuncs);
    merge_map(&an->tables, &x->ntables);
    merge_map(&an->call_tables, &x->ncall);
}

static Insn *covering_insn(const Analyzer *an, uint32_t a)
{
    for (uint32_t k = 0; k < 16; k++) {
        Insn *p = map_get(&an->insns, a - k);
        if (p && INSN_END(p) > a)
            return p;
    }
    return NULL;
}

/* the relocated dword at src lies in an immediate: immediates are encoded last */
static bool fixup_is_imm(const Insn *ins, uint32_t src)
{
    bool imm = false;
    for (int i = 0; i < ins->nops; i++)
        if (ins->ops[i].kind == OP_IMM)
            imm = true;
    return imm && src + 4 == INSN_END(ins);
}

/* value 2: seen in data (vtables, callback tables), 1: only in code */
static void add_cand(Map *cands, uint32_t t, bool from_data)
{
    uintptr_t v = (uintptr_t)map_get(cands, t);
    if (from_data)
        v = 2;
    else if (!v)
        v = 1;
    map_put(cands, t, (void *)v);
}

static void collect_candidates(Analyzer *an, Map *cands)
{
    Image *img = &an->img;
    if (img->relocs) {
        for (size_t i = 0; i < img->pe->nrelocs; i++) {
            uint32_t src = img->base + img->pe->relocs[i], v;
            if (!img_u32(img, src, &v) || !img_is_code(img, v))
                continue;
            bool src_code = img_is_code(img, src);
            if (src_code) {
                Insn *ins = covering_insn(an, src);
                if (ins) {
                    if (!fixup_is_imm(ins, src))
                        continue;
                } else if (in_data(an, src, NULL)) {
                    continue;
                }
            }
            add_cand(cands, v, !src_code);
        }
        return;
    }
    /* no relocations: aligned dwords in the data sections ... */
    for (int s = 0; s < img->pe->nsec; s++) {
        const PESection *sec = &img->pe->sec[s];
        if (sec->flags & (PE_SCN_CODE | PE_SCN_EXEC))
            continue;
        uint32_t len = sec->raw_size < sec->vsize ? sec->raw_size : sec->vsize;
        for (uint32_t off = 0; off + 4 <= len; off += 4) {
            uint32_t v;
            if (img_u32(img, img->base + sec->rva + off, &v) && img_is_code(img, v) &&
                !map_has(&img->iat, img->base + sec->rva + off))
                add_cand(cands, v, true);
        }
    }
    /* ... and immediates of known instructions (push offset, mov [x], offset) */
    for (size_t i = 0; i < an->insns.cap; i++) {
        if (an->insns.state[i] != 1)
            continue;
        const Insn *ins = an->insns.vals[i];
        if (!strcmp(ins->mn, "call") || !strcmp(ins->mn, "jmp") || is_jcc(ins->mn) || is_loop(ins->mn))
            continue;
        for (int k = 0; k < ins->nops; k++)
            if (ins->ops[k].kind == OP_IMM && ins->ops[k].size == 4 && img_is_code(img, ins->ops[k].imm))
                add_cand(cands, ins->ops[k].imm, false);
    }
}

/* Does a function plausibly start at t, judging by the bytes before it? A
 * VC6 function follows the end of another (ret, ret n, jmp, a call that
 * does not return, an import thunk jmp [iat], a jump table) or alignment
 * filler, or starts its section. Of the 5121 functions S4_Main.exe calls
 * directly, 5121 pass. */
static bool after_boundary(const Analyzer *an, uint32_t t)
{
    uint8_t p[8];
    const PESection *s = pe_section_at(an->img.pe, t - an->img.base);
    if (s && t - an->img.base == s->rva)
        return true;
    if (img_bytes(&an->img, t - 8, p, 8) != 8)
        return false;
    uint32_t last;
    if (p[7] == 0xcc || p[7] == 0x90 || p[7] == 0xc3 || p[5] == 0xc2)
        return true;
    if (p[3] == 0xe9 || p[6] == 0xeb || p[3] == 0xe8 || (p[2] == 0xff && p[3] == 0x25))
        return true;
    static const uint8_t lea_ecx[] = {0x8d, 0x49, 0x00}, lea_esp[] = {0x8d, 0x64, 0x24, 0x00},
                         lea_esp32[] = {0x8d, 0xa4, 0x24, 0x00, 0x00, 0x00, 0x00}, mov_edi[] = {0x8b, 0xff},
                         lea_ebx32[] = {0x8d, 0x9b, 0x00, 0x00, 0x00, 0x00};
    if (!memcmp(p + 5, lea_ecx, 3) || !memcmp(p + 4, lea_esp, 4) || !memcmp(p + 1, lea_esp32, 7) ||
        !memcmp(p + 6, mov_edi, 2) || !memcmp(p + 2, lea_ebx32, 6))
        return true;
    return img_u32(&an->img, t - 4, &last) && img_is_code(&an->img, last);
}

static bool eh_magic(uint32_t m)
{
    return m == 0x19930520 || m == 0x19930521 || m == 0x19930522;
}

/* Code that only the C++ exception tables point at. Every function with a
 * try block or an object to destroy registers a handler stub
 *     mov eax, offset FuncInfo ; jmp __CxxFrameHandler
 * whose FuncInfo (magic 0x1993052x) lists the unwind actions and the catch
 * blocks. MSVCRT calls those funclets, and a catch funclet returns the
 * address where its function goes on (mov eax, offset cont ; ret), which
 * MSVCRT then jumps to. None of these is a call target in the code, and in
 * S4_Main.exe the stubs are not 16-byte aligned, so the candidate rounds
 * cannot find them. */
static void eh_seeds(Analyzer *an, U32Vec *out)
{
    const Image *img = &an->img;
    size_t nstubs = 0, nunwind = 0, ncatch = 0, ncont = 0;
    for (int s = 0; s < img->pe->nsec; s++) {
        const PESection *sec = &img->pe->sec[s];
        if (!(sec->flags & (PE_SCN_CODE | PE_SCN_EXEC)) || sec->vsize < 10)
            continue;
        /* a stub can end exactly at the end of the section */
        uint32_t lo = img->base + sec->rva, hi = lo + sec->vsize - 10;
        for (uint32_t a = lo; a <= hi; a++) {
            const uint8_t *p = img->mem + (a - img->base);
            uint32_t fi, magic, maxstate, unwind, ntry, trymap;
            if (p[0] != 0xb8 || p[5] != 0xe9)
                continue;
            memcpy(&fi, p + 1, 4);
            if (!img_u32(img, fi, &magic) || !eh_magic(magic) || !img_u32(img, fi + 4, &maxstate) ||
                !img_u32(img, fi + 8, &unwind) || !img_u32(img, fi + 12, &ntry) || !img_u32(img, fi + 16, &trymap) ||
                maxstate > 100000 || ntry > 10000)
                continue;
            vec_push(out, a);
            nstubs++;
            for (uint32_t k = 0; k < maxstate; k++) {
                uint32_t action;
                if (img_u32(img, unwind + 8 * k + 4, &action) && action && img_is_code(img, action)) {
                    vec_push(out, action);
                    nunwind++;
                }
            }
            for (uint32_t t = 0; t < ntry; t++) {
                uint32_t ncatches, handlers;
                if (!img_u32(img, trymap + 20 * t + 12, &ncatches) || !img_u32(img, trymap + 20 * t + 16, &handlers) ||
                    ncatches > 1000)
                    continue;
                for (uint32_t c = 0; c < ncatches; c++) {
                    uint32_t h;
                    if (!img_u32(img, handlers + 16 * c + 12, &h) || !img_is_code(img, h))
                        continue;
                    vec_push(out, h);
                    ncatch++;
                    /* the continuation: mov eax, imm32 ; ret within the funclet */
                    for (uint32_t q = h; q < h + 512 && img_is_code(img, q + 5); q++) {
                        const uint8_t *f = img->mem + (q - img->base);
                        uint32_t cont;
                        if (f[0] != 0xb8 || f[5] != 0xc3)
                            continue;
                        memcpy(&cont, f + 1, 4);
                        if (img_is_code(img, cont)) {
                            vec_push(out, cont);
                            ncont++;
                        }
                    }
                }
            }
        }
    }
    an_log(an, "C++ EH: %zu handler stubs, %zu unwind actions, %zu catch blocks, %zu continuations", nstubs, nunwind,
           ncatch, ncont);
}

/* jmp [IAT slot] thunks. Data points at them too (the copy constructor of
 * an imported exception class in a ThrowInfo), and they sit 6 bytes apart,
 * not on the 16-byte boundaries the candidate rounds accept. */
static void thunk_seeds(Analyzer *an, U32Vec *out)
{
    const Image *img = &an->img;
    size_t n = 0;
    for (int s = 0; s < img->pe->nsec; s++) {
        const PESection *sec = &img->pe->sec[s];
        if (!(sec->flags & (PE_SCN_CODE | PE_SCN_EXEC)) || sec->vsize < 6)
            continue;
        uint32_t lo = img->base + sec->rva, hi = lo + sec->vsize - 6;
        for (uint32_t a = lo; a <= hi; a++) {
            const uint8_t *p = img->mem + (a - img->base);
            uint32_t slot;
            if (p[0] != 0xff || p[1] != 0x25)
                continue;
            memcpy(&slot, p + 2, 4);
            /* a thunk of its own follows filler, a ret or another thunk; a
             * jmp [slot] after anything else is a tail call inside a
             * function (mov ecx, obj ; jmp [slot]) */
            bool own = a - lo >= 6 &&
                       (p[-1] == 0x90 || p[-1] == 0xcc || p[-1] == 0xc3 || (p[-6] == 0xff && p[-5] == 0x25));
            if (own && map_has(&img->iat, slot)) {
                vec_push(out, a);
                n++;
                /* a call to the thunk of a function that never returns
                 * (S4_Main's _CxxThrowException at 0x5b0280) ends the
                 * caller's code like a direct call does; past it come
                 * padding and jump tables */
                const PEImport *im = map_get(&img->iat, slot);
                if (im && im->name && in_list(NORETURN_IMPORTS, im->name))
                    SET_ADD(&an->noreturn, a);
            }
        }
    }
    an_log(an, "import thunks: %zu", n);
}

void an_run(Analyzer *an, const uint32_t *extra, size_t nextra, const uint32_t *noreturn, size_t nnoreturn)
{
    for (size_t i = 0; i < nnoreturn; i++)
        SET_ADD(&an->noreturn, noreturn[i]);
    U32Vec seeds = {0};
    if (an->img.pe->entry_rva)
        vec_push(&seeds, an->img.base + an->img.pe->entry_rva);
    for (size_t i = 0; i < an->img.pe->nexp; i++) {
        const PEExport *e = &an->img.pe->exp[i];
        if (!e->forward && img_is_code(&an->img, an->img.base + e->rva))
            vec_push(&seeds, an->img.base + e->rva);
    }
    for (size_t i = 0; i < nextra; i++)
        vec_push(&seeds, extra[i]);
    eh_seeds(an, &seeds);
    thunk_seeds(an, &seeds);
    Explore x;
    explore(an, seeds.v, seeds.n, false, true, &x);
    merge(an, &x);
    explore_free(&x);
    free(seeds.v);
    an_log(an, "certain: %zu insns, %zu funcs", an->insns.n, an->funcs.n);

    bool changed = true;
    int rounds = 0;
    while (changed) {
        changed = false;
        rounds++;
        Map cands = {0};
        collect_candidates(an, &cands);
        size_t nc;
        uint32_t *sorted = map_sorted_keys(&cands, &nc);
        if (rounds == 1)
            an_log(an, "candidates: %zu", nc);
        for (size_t i = 0; i < nc; i++) {
            uint32_t t = sorted[i];
            const char *rej = map_get(&an->rejected, t);
            if (map_has(&an->funcs, t) || (rej && !strcmp(rej, "final")))
                continue;
            bool from_data = (uintptr_t)map_get(&cands, t) == 2;
            if (map_has(&an->insns, t)) {
                /* A known instruction (mid-function pointer): make it an
                 * entry. From the data of a module without relocations any
                 * number can point into code, so there only a 16-byte
                 * boundary counts, where VC6 starts functions (static
                 * constructors in the _initterm table, decoded before as
                 * the tail of the function above them). In S4_Main.exe the
                 * text "ATE" of a string ending in "_GATE" (0x00455441) had
                 * cut a function in two between a cmp and its jae. */
                if (!an->img.relocs && from_data && (t & 15)) {
                    map_put(&an->rejected, t, "final");
                    continue;
                }
                SET_ADD(&an->funcs, t);
                changed = true;
                continue;
            }
            if (in_data(an, t, NULL)) {
                map_put(&an->rejected, t, "final");
                continue;
            }
            /* Without relocations any number that happens to point into code
             * is a candidate, and one garbage function accepted early blocks
             * real ones by overlapping them. VC6 starts functions on 16-byte
             * boundaries (4491 of the 4516 directly called functions in
             * S4_Main.exe) right after the end of another function, so only
             * such addresses become new functions here, and the strict checks
             * apply to data too. */
            if (!an->img.relocs && ((t & 15) || !after_boundary(an, t))) {
                map_put(&an->rejected, t, "final");
                continue;
            }
            explore(an, &t, 1, true, !from_data || !an->img.relocs, &x);
            if (x.ok) {
                merge(an, &x);
                changed = true;
                map_del(&an->rejected, t);
            } else {
                map_put(&an->rejected, t, xstrdup(x.reason));
            }
            explore_free(&x);
        }
        free(sorted);
        map_free(&cands);
        if (rounds >= 20)
            break;
    }
    an_log(an, "after candidates (%d rounds): %zu insns, %zu funcs, %zu jump tables, %zu call tables, %zu rejected",
           rounds, an->insns.n, an->funcs.n, an->tables.n, an->call_tables.n, an->rejected.n);
}
