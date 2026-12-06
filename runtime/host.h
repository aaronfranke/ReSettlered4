/* Operating system services the runtime needs. host_posix.c implements
 * them for Linux and macOS; a Windows port only has to provide this file's
 * functions again (VirtualAlloc, CreateThread, a vectored exception
 * handler). */
#ifndef S4R_HOST_H
#define S4R_HOST_H

#include <stdbool.h>
#include <stdint.h>

/* Reserve 4 GiB + 64 KiB of address space at MEMBASE, inaccessible. */
bool host_reserve(void *base, uint64_t size);
/* Make [p, p+size) readable and writable. */
bool host_commit(void *p, uint64_t size);
/* Run fn on a new thread with the given stack size. */
bool host_thread(void *(*fn)(void *), uint64_t stack_size);
/* Report faults inside the guest range with the guest address. */
void host_fault_handler(void (*report)(uint64_t host_addr, int sig));
uint64_t host_time_us(void);
void host_sleep_us(uint64_t us);
/* Sleep until an absolute host_time_us() deadline. */
void host_sleep_until_us(uint64_t deadline);

/* Coroutines on the calling host thread, one per guest thread (thread.c):
 * each has its own host stack, and switching saves the host registers.
 * host_coro_main() turns the running thread into the first one;
 * host_coro_new() starts fn(arg) on a stack of stack_size bytes at the
 * first switch to it. fn must never return. */
typedef struct HostCoro HostCoro;
HostCoro *host_coro_main(void);
HostCoro *host_coro_new(void (*fn)(void *), void *arg, uint64_t stack_size);
void host_coro_switch(HostCoro *to);

#endif
