/* Structured exception handling: RaiseException and RtlUnwind.
 *
 * As on x86 Windows, the handlers form a chain of registrations
 * {next, handler} starting at fs:[0], kept by the guest code itself. The
 * handlers are guest code (MSVCRT's __CxxFrameHandler and _except_handler3
 * do the C++ and __try work), so this file only builds the records and
 * walks the chain.
 *
 * A handler that catches does not return: MSVCRT jumps to the catch
 * block's continuation inside the function that caught, with that
 * function's stack. guest_call() then reports false, and every native
 * frame here returns at once so the host frames in between unwind (see
 * rt_ret_mismatch). */
#include <string.h>

#include "rt.h"

#define EXCEPTION_NONCONTINUABLE 0x01u
#define EXCEPTION_UNWINDING 0x02u
#define EXCEPTION_EXIT_UNWIND 0x04u
#define STATUS_UNWIND 0xc0000027u
#define CHAIN_END 0xffffffffu

#define CONTEXT_SIZE 0x2cc
#define RECORD_SIZE 0x50

enum { ExceptionContinueExecution, ExceptionContinueSearch, ExceptionNestedException, ExceptionCollidedUnwind };

static uint32_t chain_head(void) { return RD(current_teb()); }
static void set_chain_head(uint32_t f) { WD(current_teb(), f); }

/* CONTEXT of the moment the native function returns to its caller */
static void save_context(uint32_t ctx, uint32_t eip, uint32_t esp)
{
    memset(MEM + ctx, 0, CONTEXT_SIZE);
    WD(ctx + 0x00, 0x0001003fu);    /* CONTEXT_ALL for i386 */
    WD(ctx + 0x9c, EDI);
    WD(ctx + 0xa0, ESI);
    WD(ctx + 0xa4, EBX);
    WD(ctx + 0xa8, EDX);
    WD(ctx + 0xac, ECX);
    WD(ctx + 0xb0, EAX);
    WD(ctx + 0xb4, EBP);
    WD(ctx + 0xb8, eip);
    WD(ctx + 0xc0, GET_EFLAGS());
    WD(ctx + 0xc4, esp);
}

static void load_context(uint32_t ctx)
{
    EDI = RD(ctx + 0x9c);
    ESI = RD(ctx + 0xa0);
    EBX = RD(ctx + 0xa4);
    EDX = RD(ctx + 0xa8);
    ECX = RD(ctx + 0xac);
    EAX = RD(ctx + 0xb0);
    EBP = RD(ctx + 0xb4);
    SET_EFLAGS(RD(ctx + 0xc0));
    ESP = RD(ctx + 0xc4);
}

/* handler(record, frame, context, dispatcher context), cdecl; false if it
 * left through a catch */
static bool call_handler(uint32_t frame, uint32_t record, uint32_t ctx, uint32_t disp, uint32_t *result)
{
    uint32_t handler = RD(frame + 4);
    PUSH32(disp);
    PUSH32(ctx);
    PUSH32(frame);
    PUSH32(record);
    if (!guest_call(handler))
        return false;
    ESP += 16;
    *result = EAX;
    return true;
}

static _Noreturn void unhandled(uint32_t record, uint32_t where)
{
    uint32_t code = RD(record);
    if (code == 0xe06d7363 && RD(record + 16) >= 3) {
        /* a C++ throw: parameters are magic, object, ThrowInfo */
        uint32_t info = RD(record + 20 + 8), types = info ? RD(info + 12) : 0;
        uint32_t first = types && RD(types) ? RD(types + 4) : 0;
        uint32_t td = first ? RD(first + 4) : 0;
        fatal("unhandled C++ exception %s thrown at 0x%08x (%s)", td ? gstr(td + 8) : "?", where,
              module_name_at(where));
    }
    fatal("unhandled exception 0x%08x at 0x%08x (%s)", code, where, module_name_at(where));
}

static void s_RaiseException(void)
{
    uint32_t ret = RD(ESP), code = ARG(0), flags = ARG(1), nargs = ARG(2), args = ARG(3);
    uint32_t caller_esp = ESP + 4 + 16;
    if (nargs > 15)
        nargs = 15;
    uint32_t ctx = (ESP - 0x40 - CONTEXT_SIZE) & ~15u, record = ctx - RECORD_SIZE, disp = record - 16;
    save_context(ctx, ret, caller_esp);
    memset(MEM + record, 0, RECORD_SIZE);
    WD(record, code);
    WD(record + 4, flags & EXCEPTION_NONCONTINUABLE);
    WD(record + 12, ret);
    WD(record + 16, nargs);
    for (uint32_t i = 0; i < nargs; i++)
        WD(record + 20 + 4 * i, RD(args + 4 * i));
    uint32_t saved_esp = ESP;
    ESP = disp - 16;
    LOGV("RaiseException(0x%08x) from 0x%08x", code, ret);
    for (uint32_t frame = chain_head(); frame != CHAIN_END; frame = RD(frame)) {
        if (frame < ESP || frame > RD(current_teb() + 4))      /* the thread's stack base */
            fatal("SEH chain broken at 0x%08x while dispatching 0x%08x", frame, code);
        uint32_t result;
        if (!call_handler(frame, record, ctx, disp, &result))
            return;
        if (result == ExceptionContinueExecution) {
            if (RD(record + 4) & EXCEPTION_NONCONTINUABLE)
                fatal("handler at 0x%08x continued a noncontinuable exception 0x%08x", RD(frame + 4), code);
            load_context(ctx);
            cpu.last_ret = RD(ctx + 0xb8);
            return;
        }
        if (result != ExceptionContinueSearch && result != ExceptionNestedException)
            fatal("exception handler at 0x%08x returned %u", RD(frame + 4), result);
    }
    ESP = saved_esp;
    unhandled(record, ret);
}

static void s_RtlUnwind(void)
{
    uint32_t ret = RD(ESP), target = ARG(0), target_ip = ARG(1), record = ARG(2), value = ARG(3);
    uint32_t caller_esp = ESP + 4 + 16;
    uint32_t ctx = (ESP - 0x40 - CONTEXT_SIZE) & ~15u, own = ctx - RECORD_SIZE, disp = own - 16;
    save_context(ctx, ret, caller_esp);
    if (!record) {
        memset(MEM + own, 0, RECORD_SIZE);
        WD(own, STATUS_UNWIND);
        WD(own + 12, ret);
        record = own;
    }
    WD(record + 4, RD(record + 4) | EXCEPTION_UNWINDING | (target ? 0 : EXCEPTION_EXIT_UNWIND));
    uint32_t saved = ESP;
    ESP = disp - 16;
    LOGV("RtlUnwind(to 0x%08x) from 0x%08x", target, ret);
    uint32_t frame = chain_head();
    while (frame != CHAIN_END && frame != target) {
        if (target && frame > target)
            fatal("RtlUnwind: frame 0x%08x is not on the chain", target);
        uint32_t result;
        if (!call_handler(frame, record, ctx, disp, &result))
            return;
        if (result != ExceptionContinueSearch && result != ExceptionCollidedUnwind)
            fatal("unwind handler at 0x%08x returned %u", RD(frame + 4), result);
        frame = RD(frame);
        set_chain_head(frame);
    }
    ESP = saved;
    RET_STD(4, value);
    /* MSVCRT passes the address right after its call; anything else is a
     * jump the caller asked for */
    if (target_ip && target_ip != ret)
        cpu.last_ret = target_ip;
}

const NativeExport seh_exports[] = {
    {"kernel32", "RaiseException", s_RaiseException},
    {"kernel32", "RtlUnwind", s_RtlUnwind},
    {"ntdll", "RtlUnwind", s_RtlUnwind},
    {NULL, NULL, NULL},
};
