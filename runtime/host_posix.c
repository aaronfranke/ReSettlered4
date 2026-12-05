/* host.h for Linux and macOS. */
#define _GNU_SOURCE
#include <pthread.h>
#include <signal.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

#include "host.h"

#ifndef MAP_NORESERVE
#define MAP_NORESERVE 0
#endif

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

static void (*fault_report)(uint64_t, int);

static void on_fault(int sig, siginfo_t *si, void *uc)
{
    (void)uc;
    fault_report((uint64_t)(uintptr_t)si->si_addr, sig);
}

void host_fault_handler(void (*report)(uint64_t host_addr, int sig))
{
    fault_report = report;
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = on_fault;
    sa.sa_flags = SA_SIGINFO;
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
