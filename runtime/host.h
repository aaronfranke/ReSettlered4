/* What the runtime needs from the operating system: host_posix.c for Linux and
 * macOS, host_win32.c for Windows. */
#ifndef S4R_HOST_H
#define S4R_HOST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Reserve 4 GiB + 64 KiB of address space at MEMBASE, inaccessible. */
bool host_reserve(void *base, uint64_t size);
/* Reserve inaccessible address space at an address chosen by the host. */
void *host_reserve_any(uint64_t size);
/* Make [p, p+size) readable and writable. */
bool host_commit(void *p, uint64_t size);
/* Run fn on a new thread with the given stack size. */
bool host_thread(void *(*fn)(void *), uint64_t stack_size);
/* Report faults inside the guest range with the guest address, and the code at pc. */
void host_fault_handler(void (*report)(uint64_t host_addr, uint64_t pc, int sig));
/* the module (and on Linux and macOS the symbol) code at pc belongs to, or "" */
void host_code_name(uint64_t pc, char *out, size_t n);
/* the host's own call stack to stderr, for a fatal stop */
void host_backtrace(void);
uint64_t host_time_us(void);
void host_sleep_us(uint64_t us);
/* Sleep until an absolute host_time_us() deadline. */
void host_sleep_until_us(uint64_t deadline);
/* One copy of the program per data folder: an exclusive lock on path, held until the
 * process exits. Retries for a few seconds, for a restart that starts before the old
 * process is gone. False while another copy holds it. */
bool host_lock_instance(const char *path);

/* Coroutines on the calling host thread, one per guest thread, each on its own stack;
 * host_coro_new's fn starts at the first switch and must never return. */
typedef struct HostCoro HostCoro;
HostCoro *host_coro_main(void);
HostCoro *host_coro_new(void (*fn)(void *), void *arg, uint64_t stack_size);
void host_coro_switch(HostCoro *to);
/* Free a finished coroutine and its stack; never the main one. */
void host_coro_free(HostCoro *c);

#ifdef _WIN32
/* Runs a console program to its end without a console window, dir_first (or NULL) ahead of
 * PATH; standard output and error together in *out (free()), false with the error in *code. */
bool host_run_hidden(const char *const *args, const char *dir_first, char **out, size_t *n, int *code);
#endif

#endif
