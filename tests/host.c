#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdatomic.h>

#include "host.h"

static HostCoro *main_coro;
static unsigned switched;
static atomic_bool thread_ran;

static void *worker_thread(void *arg)
{
    (void)arg;
    atomic_store(&thread_ran, true);
    return NULL;
}

#ifdef __i386__
static unsigned short control_word(void)
{
    unsigned short word;
    __asm__ volatile("fnstcw %0" : "=m"(word));
    return word;
}

static void set_control_word(unsigned short word)
{
    __asm__ volatile("fldcw %0" : : "m"(word));
}
#endif // __i386__

static void coroutine(void *arg)
{
    (void)arg;
#ifdef __i386__
    unsigned short word = (control_word() & ~0x0c00u) | 0x0800u;
    set_control_word(word);
#endif
    for (;;) {
        switched++;
        host_coro_switch(main_coro);
#ifdef __i386__
        if (control_word() != word) {
            exit(3);
        }
#endif
    }
}

int main(int argc, char **argv)
{
    const char *quoted = "space and \"quote\" ending\\";
    if (argc > 1 && (!strcmp(argv[1], "child") || !strcmp(argv[1], "child-env"))) {
        if (argc != 3 || strcmp(argv[2], quoted)) {
            return 38;
        }
        if (!strcmp(argv[1], "child-env")) {
            const char *path = getenv("PATH");
            if (!path || strncmp(path, "C:\\s4 test bin;", strlen("C:\\s4 test bin;"))) {
                return 39;
            }
        }
        puts("child-output");
        return 37;
    }
    if (!host_thread(worker_thread, 64 * 1024)) {
        return 11;
    }
    uint64_t deadline = host_time_us() + 5000000;
    while (!atomic_load(&thread_ran) && host_time_us() < deadline) {
        host_sleep_us(1000);
    }
    if (!atomic_load(&thread_ran)) {
        return 12;
    }
    main_coro = host_coro_main();
    if (!main_coro) {
        puts("host fibers unavailable");
        return 77;
    }
    HostCoro *other = host_coro_new(coroutine, NULL, 1 << 20);
    if (!other) {
        return 1;
    }
#ifdef __i386__
    unsigned short original_word = control_word();
#endif
    for (unsigned i = 1; i <= 100; i++) {
        host_coro_switch(other);
        if (switched != i) {
            return 2;
        }
#ifdef __i386__
        if (control_word() != original_word) {
            return 4;
        }
#endif
    }
    uint64_t before = host_time_us();
    host_sleep_us(2000);
    if (host_time_us() < before) {
        return 5;
    }
#ifdef _WIN32
    const char *args[] = {argv[0], "child", quoted, NULL};
    char *output;
    size_t size;
    int code;
    if (!host_run_hidden(args, NULL, &output, &size, &code)) {
        return 6;
    }
    bool ok = code == 37 && output && strstr(output, "child-output");
    free(output);
    if (!ok) {
        return 7;
    }
    const char *path = getenv("PATH");
    size_t path_size = path ? strlen(path) + 1 : 1;
    char *original_path = malloc(path_size);
    if (!original_path) {
        return 8;
    }
    memcpy(original_path, path ? path : "", path_size);
    args[1] = "child-env";
    if (!host_run_hidden(args, "C:\\s4 test bin", &output, &size, &code)) {
        return 9;
    }
    ok = code == 37 && output && strstr(output, "child-output")
         && !strcmp(original_path, getenv("PATH") ? getenv("PATH") : "");
    free(original_path);
    free(output);
    if (!ok) {
        return 10;
    }
#endif // _WIN32
    puts("host thread, coroutine, FPU, timing and subprocess tests passed");
    return 0;
}
