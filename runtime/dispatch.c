/* From guest addresses to translated functions, and the loud stops for
 * everything the translation does not cover. */
#include <stdio.h>
#include <string.h>

#include "host.h"
#include "rt.h"

CPU cpu;
uint32_t rt_shadow[SHADOW_MAX];
uint32_t rt_shadow_top;
volatile int rt_yield_pending;

GuestFn find_function(uint32_t addr)
{
    size_t lo = 0, hi = gen_nfuncs;
    while (lo < hi) {
        size_t mid = (lo + hi) / 2;
        if (gen_functable[mid].addr < addr)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo < gen_nfuncs && gen_functable[lo].addr == addr ? gen_functable[lo].fn : NULL;
}

/* The translated function that contains addr, if any: helps tell a jump
 * into the middle of known code from a jump into unknown code. */
static uint32_t function_before(uint32_t addr)
{
    size_t lo = 0, hi = gen_nfuncs;
    while (lo < hi) {
        size_t mid = (lo + hi) / 2;
        if (gen_functable[mid].addr <= addr)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo ? gen_functable[lo - 1].addr : 0;
}

/* what: "call" or "jump"; where: how site relates to it */
static _Noreturn void untranslated(const char *what, uint32_t target, const char *where, uint32_t site)
{
    uint32_t before = function_before(target);
    fatal("%s to untranslated address 0x%08x (%s), %s 0x%08x (%s); nearest function below: 0x%08x.\n"
          "Add 0x%08x to extra_entries in the module's config if it is code.",
          what, target, module_name_at(target), where, site, module_name_at(site), before, target);
}

static void dispatch(const char *what, uint32_t target, const char *where, uint32_t site)
{
    if (target >= NATIVE_LO) {
        native_call(target);
        return;
    }
    GuestFn f = find_function(target);
    if (!f)
        untranslated(what, target, where, site);
    f();
}

void rt_call(uint32_t target)
{
    /* the return address the CALLI just pushed: the call ends there */
    dispatch("call", target, "returning to", RD(ESP));
}

void rt_jump(uint32_t target, uint32_t site)
{
    dispatch("jump", target, "at", site);
}

void guest_call(uint32_t target)
{
    PUSH32(RT_RETURN);
    SHADOW_PUSH(RT_RETURN);
    dispatch("call", target, "from the runtime", 0);
    rt_shadow_top--;
    if (cpu.last_ret != RT_RETURN && rt_ret_mismatch(RT_RETURN, 0))
        fatal("code called from the runtime at 0x%08x unwound past it (returned to 0x%08x)", target,
              cpu.last_ret);
}

int rt_ret_mismatch(uint32_t expected, uint32_t site)
{
    for (;;) {
        uint32_t got = cpu.last_ret;
        if (got == expected)
            return 0;
        /* an outer frame's return address: unwind the host stack to it */
        for (uint32_t i = rt_shadow_top; i-- > 0;)
            if (rt_shadow[i] == got)
                return 1;
        /* push addr; ret, or a return into code nobody called: run it as a
         * continuation of this frame */
        GuestFn f = find_function(got);
        if (!f)
            rt_bad_ret(expected, site);
        SHADOW_PUSH(expected);
        f();
        rt_shadow_top--;
    }
}

void rt_bad_ret(uint32_t expected, uint32_t site)
{
    if (rt_shadow_top >= SHADOW_MAX)
        fatal("guest call stack overflow (more than %u nested calls) at 0x%08x", SHADOW_MAX, site);
    untranslated("return", cpu.last_ret, "after the call at", site);
}

void rt_bad_jump(uint32_t site, uint32_t target)
{
    fatal("jump table at 0x%08x selected 0x%08x, which the analysis did not find", site, target);
}

void rt_unimpl(uint32_t site, const char *text)
{
    fatal("untranslated instruction at 0x%08x: %s", site, text);
}

void rt_fallthrough(uint32_t site)
{
    fatal("execution ran into undecoded code at 0x%08x", site);
}

void rt_noreturn(uint32_t site)
{
    fatal("a function that never returns returned, after the call at 0x%08x", site);
}

void rt_int(uint32_t n, uint32_t site)
{
    fatal("int 0x%x at 0x%08x%s", n, site, n == 3 ? " (breakpoint: the game asserted or crashed)" : "");
}

void rt_div0(uint32_t site)
{
    fatal("divide error at 0x%08x", site);
}

void rt_load_seg(int seg, uint16_t sel)
{
    /* the flat model: only fs and gs have a base, and Win32 code does not
     * load them */
    if (seg == SEG_FS || seg == SEG_GS)
        fatal("segment load of %s with 0x%x", seg == SEG_FS ? "fs" : "gs", sel);
    cpu.sreg[seg] = sel;
}

void rt_hlt(void) { fatal("hlt"); }
void rt_cli(void) { fatal("cli"); }
void rt_sti(void) { fatal("sti"); }

uint8_t rt_in8(uint16_t port) { fatal("in from port 0x%x", port); }
uint16_t rt_in16(uint16_t port) { fatal("in from port 0x%x", port); }
uint32_t rt_in32(uint16_t port) { fatal("in from port 0x%x", port); }
void rt_out8(uint16_t port, uint8_t v) { fatal("out 0x%x to port 0x%x", v, port); }
void rt_out16(uint16_t port, uint16_t v) { fatal("out 0x%x to port 0x%x", v, port); }
void rt_out32(uint16_t port, uint32_t v) { fatal("out 0x%x to port 0x%x", v, port); }

uint32_t rt_special(uint32_t site, const char *what, uint32_t arg)
{
    (void)arg;
    if (!strncmp(what, "cpuid", 5)) {
        /* A Pentium II class CPU with FPU and TSC only: no MMX, since the
         * translation does not cover MMX instructions, so the game takes
         * its plain x86 paths. */
        uint32_t leaf = EAX;
        if (leaf == 0) {
            EAX = 1;
            EBX = 0x756e6547;   /* "GenuineIntel" */
            EDX = 0x49656e69;
            ECX = 0x6c65746e;
        } else if (leaf == 1) {
            EAX = 0x00000652;   /* family 6, model 5 */
            EBX = ECX = 0;
            EDX = 0x00000011;   /* FPU, TSC */
        } else {
            EAX = EBX = ECX = EDX = 0;
        }
        return 0;
    }
    if (!strncmp(what, "rdtsc", 5)) {
        /* a 1 GHz time stamp counter */
        uint64_t t = host_time_us() * 1000;
        EAX = (uint32_t)t;
        EDX = (uint32_t)(t >> 32);
        return 0;
    }
    fatal("instruction %s at 0x%08x is not supported", what, site);
}

void rt_yield(void)
{
    rt_yield_pending = 0;
}

void print_backtrace(void)
{
    if (!rt_shadow_top)
        return;
    fprintf(stderr, "guest call stack (return addresses, innermost first):\n");
    for (uint32_t i = rt_shadow_top, n = 0; i-- > 0 && n < 24; n++)
        fprintf(stderr, "  0x%08x  %s\n", rt_shadow[i], module_name_at(rt_shadow[i]));
}
