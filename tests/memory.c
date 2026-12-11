#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#include "rt.h"

CPU cpu;

void fatal(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    vfprintf(stderr, fmt, args);
    va_end(args);
    exit(1);
}

static void check(bool condition, const char *what)
{
    if (!condition) {
        fatal("failed: %s\n", what);
    }
}

int main(void)
{
    mem_init();
    mem_commit(0x00400000, 0x30000);
    mem_commit(0x78000000, 0x50000);
    mem_commit(TEB_ADDR, 0x2000);
    WD(0x0040fffe, 0x12345678);
    check(RD(0x0040fffe) == 0x12345678, "unaligned access across a mapping boundary");
    WD(0x78001234, 0xaabbccdd);
    check(RD(0x78001234) == 0xaabbccdd, "translated CRT address");
    WD(TEB_ADDR, 0x11223344);
    check(RD(TEB_ADDR) == 0x11223344, "guest TEB does not alias host TEB");
    WD(NATIVE_LO, 0x55667788);
    check(RD(NATIVE_LO) == 0x55667788, "high guest address");

    uint32_t a = region_alloc(0, 0x20000), b = region_alloc(0, 0x30000);
    check(a && b && b == a + 0x20000, "adjacent regions");
    memset(MEM_PTR(a), 0x5a, 0x20000);
    check(region_free(a) && region_free(b), "free regions");
    uint32_t c = region_alloc(0, 0x50000);
    check(c == a, "reuse regions as a larger contiguous allocation");
    memset(MEM_PTR(c), 0x6b, 0x50000);
    check(RB(c + 0x4ffff) == 0x6b, "bulk access across reused regions");

    uint32_t heap = process_heap();
    uint32_t p = heap_alloc(heap, 0x20001, true);
    check(p && RB(p + 0x20000) == 0, "zeroed heap allocation");
    WD(p, 0x99887766);
    p = heap_realloc(heap, p, 0x40000, true);
    check(p && RD(p) == 0x99887766 && RB(p + 0x3ffff) == 0, "heap growth preserves data");
    check(heap_free(heap, p), "free heap allocation");
    printf("guest memory tests passed (%zu-bit host)\n", sizeof(void *) * 8);
    return 0;
}
