/* host.h for Windows. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>

#include "host.h"

#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x2
#endif

static uint64_t reserved_base, reserved_size;

bool host_reserve(void *base, uint64_t size)
{
    void *p = VirtualAlloc(base, size, MEM_RESERVE, PAGE_NOACCESS);
    if (p != base) {
        if (p)
            VirtualFree(p, 0, MEM_RELEASE);
        return false;
    }
    reserved_base = (uint64_t)(uintptr_t)base;
    reserved_size = size;
    return true;
}

/* Committed pages are zero until first touched, like fresh mmap pages, but
 * they count against the commit limit right away. */
bool host_commit(void *p, uint64_t size)
{
    return VirtualAlloc(p, size, MEM_COMMIT, PAGE_READWRITE) == p;
}

typedef struct {
    void *(*fn)(void *);
} ThreadStart;

static DWORD WINAPI thread_start(void *arg)
{
    ThreadStart start = *(ThreadStart *)arg;
    HeapFree(GetProcessHeap(), 0, arg);
    start.fn(NULL);
    return 0;
}

bool host_thread(void *(*fn)(void *), uint64_t stack_size)
{
    ThreadStart *start = HeapAlloc(GetProcessHeap(), 0, sizeof *start);
    if (!start)
        return false;
    start->fn = fn;
    /* Without the flag the size is committed at once instead of reserved */
    HANDLE t = CreateThread(NULL, (SIZE_T)stack_size, thread_start, start,
                            STACK_SIZE_PARAM_IS_A_RESERVATION, NULL);
    if (!t) {
        HeapFree(GetProcessHeap(), 0, start);
        return false;
    }
    CloseHandle(t);
    return true;
}

/* Coroutines are Windows fibers. FIBER_FLAG_FLOAT_SWITCH keeps the x87
 * and SSE state per fiber, which the C code of each guest thread uses. */
struct HostCoro {
    void *fiber;
    void (*fn)(void *);
    void *arg;
};

HostCoro *host_coro_main(void)
{
    static HostCoro main_coro;
    main_coro.fiber = ConvertThreadToFiberEx(NULL, FIBER_FLAG_FLOAT_SWITCH);
    return main_coro.fiber ? &main_coro : NULL;
}

static VOID CALLBACK coro_entry(LPVOID p)
{
    HostCoro *c = p;
    c->fn(c->arg);
    ExitProcess(3);             /* fn must not return: the fiber has no caller */
}

HostCoro *host_coro_new(void (*fn)(void *), void *arg, uint64_t stack_size)
{
    HostCoro *c = HeapAlloc(GetProcessHeap(), 0, sizeof *c);
    if (!c)
        return NULL;
    c->fn = fn;
    c->arg = arg;
    /* the stack is reserved, 64 KiB committed: pages come as it grows */
    c->fiber = CreateFiberEx(64 * 1024, (SIZE_T)stack_size, FIBER_FLAG_FLOAT_SWITCH, coro_entry, c);
    if (!c->fiber) {
        HeapFree(GetProcessHeap(), 0, c);
        return NULL;
    }
    return c;
}

void host_coro_switch(HostCoro *to) { SwitchToFiber(to->fiber); }

static void (*fault_report)(uint64_t, uint64_t, int);

static int fault_signal(DWORD code)
{
    switch (code) {
    case EXCEPTION_ACCESS_VIOLATION:
    case EXCEPTION_IN_PAGE_ERROR:
    case EXCEPTION_STACK_OVERFLOW:
        return SIGSEGV;
    case EXCEPTION_ILLEGAL_INSTRUCTION:
    case EXCEPTION_PRIV_INSTRUCTION:
        return SIGILL;
    case EXCEPTION_INT_DIVIDE_BY_ZERO:
    case EXCEPTION_INT_OVERFLOW:
        return SIGFPE;
    default:
        return 0;
    }
}

static uint64_t fault_address(EXCEPTION_RECORD *er)
{
    if ((er->ExceptionCode == EXCEPTION_ACCESS_VIOLATION
         || er->ExceptionCode == EXCEPTION_IN_PAGE_ERROR)
        && er->NumberParameters >= 2)
        return (uint64_t)er->ExceptionInformation[1];
    return (uint64_t)(uintptr_t)er->ExceptionAddress;
}

/* Vectored handlers see first-chance exceptions, also ones SDL or a driver catch: a fault
 * in the guest range is always fatal and reported here, others only when nobody handled them. */
static LONG WINAPI on_guest_fault(EXCEPTION_POINTERS *ep)
{
    EXCEPTION_RECORD *er = ep->ExceptionRecord;
    if (er->ExceptionCode != EXCEPTION_ACCESS_VIOLATION || er->NumberParameters < 2)
        return EXCEPTION_CONTINUE_SEARCH;
    uint64_t a = (uint64_t)er->ExceptionInformation[1];
    if (a >= reserved_base && a - reserved_base < reserved_size)
        fault_report(a, (uint64_t)(uintptr_t)er->ExceptionAddress, SIGSEGV);
    return EXCEPTION_CONTINUE_SEARCH;
}

static LONG WINAPI on_unhandled(EXCEPTION_POINTERS *ep)
{
    EXCEPTION_RECORD *er = ep->ExceptionRecord;
    int sig = fault_signal(er->ExceptionCode);
    if (sig)
        fault_report(fault_address(er), (uint64_t)(uintptr_t)er->ExceptionAddress, sig);
    return EXCEPTION_CONTINUE_SEARCH;
}

void host_code_name(uint64_t pc, char *out, size_t n)
{
    HMODULE m;
    char path[MAX_PATH];
    out[0] = 0;
    if (!pc || !GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS
                                       | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                   (LPCSTR)(uintptr_t)pc, &m)
        || !GetModuleFileNameA(m, path, sizeof path))
        return;
    const char *file = strrchr(path, '\\');
    snprintf(out, n, "%s+0x%llx", file ? file + 1 : path, (unsigned long long)(pc - (uint64_t)(uintptr_t)m));
}

void host_backtrace(void)
{
    void *pcs[48];
    USHORT n = CaptureStackBackTrace(0, 48, pcs, NULL);
    fprintf(stderr, "host call stack:\n");
    for (USHORT i = 0; i < n; i++) {
        char name[512];
        host_code_name((uint64_t)(uintptr_t)pcs[i], name, sizeof name);
        fprintf(stderr, "  %p  %s\n", pcs[i], name[0] ? name : "TinyCC's code or none");
    }
}

void host_fault_handler(void (*report)(uint64_t host_addr, uint64_t pc, int sig))
{
    fault_report = report;
    AddVectoredExceptionHandler(1, on_guest_fault);
    SetUnhandledExceptionFilter(on_unhandled);
}

uint64_t host_time_us(void)
{
    static LARGE_INTEGER freq;
    LARGE_INTEGER now;
    if (!freq.QuadPart)
        QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&now);
    return (uint64_t)(now.QuadPart / freq.QuadPart) * 1000000u
           + (uint64_t)(now.QuadPart % freq.QuadPart) * 1000000u / (uint64_t)freq.QuadPart;
}

/* Sleep() waits whole timer ticks (often 15.6 ms); a high-resolution waitable timer
 * (Windows 10 1803 on) waits to about 0.5 ms, one per thread as each has one due time. */
void host_sleep_us(uint64_t us)
{
    static __thread HANDLE timer;
    static __thread bool tried;
    if (!tried) {
        tried = true;
        timer = CreateWaitableTimerExW(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                       TIMER_ALL_ACCESS);
    }
    if (timer) {
        LARGE_INTEGER due;
        due.QuadPart = -(LONGLONG)(us * 10);    /* relative, in 100 ns units */
        if (SetWaitableTimer(timer, &due, 0, NULL, NULL, FALSE)) {
            WaitForSingleObject(timer, INFINITE);
            return;
        }
    }
    Sleep((DWORD)((us + 999) / 1000));
}

void host_sleep_until_us(uint64_t deadline)
{
    uint64_t now = host_time_us();
    if (deadline > now)
        host_sleep_us(deadline - now);
}
