/* host.h for Linux and macOS. */
#define _GNU_SOURCE
#ifdef __APPLE__
/* ucontext.h refuses to build without _XOPEN_SOURCE (it also puts the machine context
 * into ucontext_t); _DARWIN_C_SOURCE keeps the rest of the system's API visible */
#define _XOPEN_SOURCE 700
#define _DARWIN_C_SOURCE
#endif
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#if defined(__GLIBC__) || defined(__APPLE__)
#include <execinfo.h>
#define HAVE_BACKTRACE 1
#endif
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <ucontext.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

#include "host.h"
#include "rt.h"

#ifndef MAP_NORESERVE
#define MAP_NORESERVE 0
#endif

void *host_reserve_any(uint64_t size)
{
    if (size > SIZE_MAX) {
        return NULL;
    }
    void *p = mmap(NULL, (size_t)size, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    return p == MAP_FAILED ? NULL : p;
}

bool host_reserve(void *base, uint64_t size)
{
#ifdef MAP_FIXED_NOREPLACE
    int fixed = MAP_FIXED_NOREPLACE;
#else
    int fixed = 0;   /* macOS: the address is a hint, checked below */
#endif
    void *p = mmap(base, size, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE | fixed, -1, 0);
    if (p == MAP_FAILED)
        return false;
    if (p != base) {
        munmap(p, size);
        return false;
    }
    return true;
}

/* The guest asks in 4 KiB pages; Apple Silicon has 16 KiB pages and
 * mprotect refuses an address that is not aligned to them. */
bool host_commit(void *p, uint64_t size)
{
    uintptr_t page = (uintptr_t)sysconf(_SC_PAGESIZE);
    uintptr_t start = (uintptr_t)p & ~(page - 1);
    uintptr_t end = ((uintptr_t)p + size + page - 1) & ~(page - 1);
    return mprotect((void *)start, end - start, PROT_READ | PROT_WRITE) == 0;
}

bool host_thread(void *(*fn)(void *), uint64_t stack_size)
{
    pthread_attr_t attr;
    pthread_t th;
    pthread_attr_init(&attr);
    pthread_attr_setstacksize(&attr, stack_size);
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
    return pthread_create(&th, &attr, fn, NULL) == 0;
}

/* Coroutines are ucontext contexts with mmap'd stacks (deprecated on
 * macOS, but still working there). */
struct HostCoro {
    ucontext_t ctx;
    void (*fn)(void *);
    void *arg;
    void *stack;
    uint64_t stack_size;
    bool main;
};

static HostCoro *coro_current;

HostCoro *host_coro_main(void)
{
    static HostCoro main_coro;
    main_coro.main = true;
    coro_current = &main_coro;
    return &main_coro;
}

static void coro_entry(void)
{
    coro_current->fn(coro_current->arg);
    _exit(3);                   /* fn must not return */
}

HostCoro *host_coro_new(void (*fn)(void *), void *arg, uint64_t stack_size)
{
    /* getcontext returns twice, as setjmp does; the pointer must survive the second return */
    HostCoro *volatile c = calloc(1, sizeof *c);
    void *stack = mmap(NULL, stack_size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, -1, 0);
    if (!c || stack == MAP_FAILED) {
        free(c);
        return NULL;
    }
    c->fn = fn;
    c->arg = arg;
    c->stack = stack;
    c->stack_size = stack_size;
    getcontext(&c->ctx);
    c->ctx.uc_stack.ss_sp = stack;
    c->ctx.uc_stack.ss_size = stack_size;
    c->ctx.uc_link = NULL;
    makecontext(&c->ctx, coro_entry, 0);
    return c;
}

void host_coro_switch(HostCoro *to)
{
    HostCoro *from = coro_current;
    coro_current = to;
    swapcontext(&from->ctx, &to->ctx);
}

void host_coro_free(HostCoro *c)
{
    if (!c || c->main)
        return;
    munmap(c->stack, (size_t)c->stack_size);
    free(c);
}

static void (*fault_report)(uint64_t, uint64_t, int);

/* Only write() here: the detailed report may need a lock the faulting code held. */
static void fault_write(const char *s, size_t n)
{
    while (n) {
        ssize_t k = write(STDERR_FILENO, s, n);
        if (k <= 0)
            return;
        s += k;
        n -= (size_t)k;
    }
}

static void fault_text(const char *s)
{
    size_t n = 0;
    while (s[n])
        n++;
    fault_write(s, n);
}

static void fault_hex(uint64_t v)
{
    char b[16];
    int i = 16;
    do {
        b[--i] = "0123456789abcdef"[v & 15];
        v >>= 4;
    } while (v && i > 0);
    fault_write(b + i, (size_t)(16 - i));
}

static void fault_uint(unsigned v)
{
    char b[10];
    int i = 10;
    do {
        b[--i] = (char)('0' + v % 10);
        v /= 10;
    } while (v && i > 0);
    fault_write(b + i, (size_t)(10 - i));
}

static void on_fault(int sig, siginfo_t *si, void *uc)
{
    static volatile sig_atomic_t in_fault;
    const ucontext_t *u = uc;
    uint64_t pc = 0;
#if defined(__linux__) && defined(__x86_64__)
    pc = (uint64_t)u->uc_mcontext.gregs[REG_RIP];
#elif defined(__linux__) && defined(__aarch64__)
    pc = (uint64_t)u->uc_mcontext.pc;
#elif defined(__APPLE__) && defined(__x86_64__)
    pc = (uint64_t)u->uc_mcontext->__ss.__rip;
#elif defined(__APPLE__) && defined(__aarch64__)
    pc = (uint64_t)u->uc_mcontext->__ss.__pc;
#else
    (void)u;
#endif
    if (in_fault)
        _exit(2);
    in_fault = 1;
    uint64_t a = (uint64_t)(uintptr_t)si->si_addr;
    bool guest = a >= MEMBASE && a < MEMBASE + 0x100000000ULL;
    fault_text("[fatal] ");
    fault_text(guest ? "guest memory fault" : "host fault");
    fault_text(" (signal ");
    fault_uint((unsigned)sig);
    fault_text(guest ? ") at guest address 0x" : ") at 0x");
    fault_hex(guest ? a - MEMBASE : a);
    fault_text(", code at 0x");
    fault_hex(pc);
    fault_text("\n");
    if (fault_report)
        fault_report(a, pc, sig);
    _exit(2);
}

void host_code_name(uint64_t pc, char *out, size_t n)
{
    Dl_info di;
    out[0] = 0;
    if (!pc || !dladdr((void *)(uintptr_t)pc, &di) || !di.dli_fname)
        return;
    const char *file = strrchr(di.dli_fname, '/');
    snprintf(out, n, "%s+0x%llx%s%s", file ? file + 1 : di.dli_fname,
             (unsigned long long)(pc - (uint64_t)(uintptr_t)di.dli_fbase), di.dli_sname ? ", in " : "",
             di.dli_sname ? di.dli_sname : "");
}

void host_backtrace(void)
{
    void *pcs[48];
#ifdef HAVE_BACKTRACE
    int n = backtrace(pcs, 48);
#else
    int n = 0;
#endif
    fprintf(stderr, "host call stack:\n");
    for (int i = 0; i < n; i++) {
        char name[512];
        host_code_name((uint64_t)(uintptr_t)pcs[i], name, sizeof name);
        fprintf(stderr, "  %p  %s\n", pcs[i], name[0] ? name : "TinyCC's code or none");
    }
}

void host_fault_handler(void (*report)(uint64_t host_addr, uint64_t pc, int sig))
{
    static char alt_stack[64 * 1024] __attribute__((aligned(16)));
    stack_t ss;
    memset(&ss, 0, sizeof ss);
    ss.ss_sp = alt_stack;
    ss.ss_size = sizeof alt_stack;
    sigaltstack(&ss, NULL);
    fault_report = report;
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = on_fault;
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigaction(SIGSEGV, &sa, NULL);
    sigaction(SIGBUS, &sa, NULL);
}

uint64_t host_time_us(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000u + (uint64_t)ts.tv_nsec / 1000u;
}

void host_sleep_us(uint64_t us)
{
    struct timespec ts = {(time_t)(us / 1000000u), (long)(us % 1000000u) * 1000};
    nanosleep(&ts, NULL);
}

void host_sleep_until_us(uint64_t deadline)
{
    uint64_t now = host_time_us();
    if (deadline > now)
        host_sleep_us(deadline - now);
}

/* The open descriptor is the lock: the system drops it when the process ends. */
bool host_lock_instance(const char *path)
{
    static int fd = -1;
    if (fd >= 0)
        return true;
    fd = open(path, O_WRONLY | O_CREAT | O_CLOEXEC, 0600);
    if (fd < 0)
        return true;        /* cannot lock here: running beats refusing to start */
    for (int i = 0; i < 30; i++) {
        if (flock(fd, LOCK_EX | LOCK_NB) == 0)
            return true;
        if (errno != EWOULDBLOCK && errno != EAGAIN) {
            /* a network folder that cannot lock: two copies beat none */
            close(fd);
            fd = -1;
            return true;
        }
        host_sleep_us(100000);   /* a restart starts before the old process is gone */
    }
    close(fd);
    fd = -1;
    return false;
}
