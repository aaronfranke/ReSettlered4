/* Guest memory: where the host keeps it, regions and Win32 heaps. Heap lists live on the
 * host so guest writes cannot overwrite them. */
#include <stdlib.h>
#include <string.h>

#include "host.h"
#include "rt.h"

#define UNIT 0x10000u
#define NUNITS ((REGION_HI - REGION_LO) / UNIT)

/* per 64 KiB unit: 0 free, else the length in units of the region that
 * starts there, or UINT32_MAX inside a region */
static uint32_t units[NUNITS];

#ifndef MEMBASE
uint8_t *rt_mem_pages[0x10000];

/* in one piece of the host's memory, as a memcpy may run from one 64 KiB into the next */
static void map_pages(uint32_t first, uint32_t last)
{
    for (uint32_t i = first; i < last; i++) {
        if (rt_mem_pages[i]) {
            fatal("overlapping guest reservation at 0x%x", i * UNIT);
        }
    }
    uint8_t *p = host_reserve_any((uint64_t)(last - first) * UNIT);
    if (!p) {
        fatal("cannot reserve guest memory 0x%x+0x%x", first * UNIT, (last - first) * UNIT);
    }
    for (uint32_t i = first; i < last; i++) {
        rt_mem_pages[i] = p + (size_t)(i - first) * UNIT;
    }
}
#endif // MEMBASE

void mem_commit(uint32_t base, uint32_t size)
{
    uint64_t start = base & ~0xfffull, end = ((uint64_t)base + size + 0xfff) & ~0xfffull;
#ifndef MEMBASE
    uint32_t first = (uint32_t)(start / UNIT), last = (uint32_t)((end + UNIT - 1) / UNIT);
    if (end > 0x100000000ULL || end <= start) {
        fatal("invalid guest memory range 0x%x+0x%x", base, size);
    }
    if (!rt_mem_pages[first]) {
        map_pages(first, last);
    }
    for (uint32_t i = first; i < last; i++) {
        if (rt_mem_pages[i] != rt_mem_pages[first] + (size_t)(i - first) * UNIT) {
            fatal("noncontiguous guest memory range 0x%x+0x%x", base, size);
        }
    }
#endif // MEMBASE
    if (!host_commit(MEM_PTR(start), end - start))
        fatal("cannot commit guest memory 0x%x+0x%x", base, size);
}

void mem_init(void)
{
#ifndef MEMBASE
    /* regions come and go, and a new one may cover where two others were */
    map_pages(REGION_LO / UNIT, REGION_HI / UNIT);
#else
    if (!host_reserve(MEM, 0x100000000ULL + 0x10000))
        fatal("cannot reserve the 4 GiB guest address space at 0x%llx", (unsigned long long)MEMBASE);
#endif // MEMBASE
    /* the native function addresses are only ever called, but guest code
     * may read them (GetProcAddress results, data imports) */
    mem_commit(NATIVE_LO - 0x10000, 0u - (NATIVE_LO - 0x10000));
}

uint32_t region_alloc(uint32_t want_base, uint32_t size)
{
    uint32_t n = (size + UNIT - 1) / UNIT;
    if (!n || n > NUNITS)
        return 0;
    uint32_t first = 0, last = NUNITS - n;
    if (want_base) {
        if (want_base < REGION_LO || want_base >= REGION_HI || (want_base - REGION_LO) % UNIT)
            return 0;
        first = last = (want_base - REGION_LO) / UNIT;
        if (first + n > NUNITS)
            return 0;
    }
    for (uint32_t u = first; u <= last; u++) {
        uint32_t k = 0;
        while (k < n && !units[u + k])
            k++;
        if (k == n) {
            units[u] = n;
            for (k = 1; k < n; k++)
                units[u + k] = UINT32_MAX;
            uint32_t base = REGION_LO + u * UNIT;
            mem_commit(base, n * UNIT);
            memset(MEM_PTR(base), 0, (size_t)n * UNIT);
            return base;
        }
        u += k;
    }
    return 0;
}

bool region_free(uint32_t base)
{
    if (base < REGION_LO || base >= REGION_HI || (base - REGION_LO) % UNIT)
        return false;
    uint32_t u = (base - REGION_LO) / UNIT, n = units[u];
    if (!n || n == UINT32_MAX)
        return false;
    for (uint32_t k = 0; k < n; k++)
        units[u + k] = 0;
    return true;
}

/* header, 16 bytes: requested size, class capacity (0 for a region of its own),
 * magic with the heap's index in the top byte, and a big block's capacity */
#define HDR 16u
#define MAGIC 0x00b10c0eu
#define SEGMENT 0x400000u
#define BIG 0x100000u           /* blocks this large get a region of their own */
#define NCLASS 74               /* 64 classes of 16 bytes, then powers of two to 1 MiB */

typedef struct {
    uint32_t *v;
    size_t n, cap;
} AddrList;

typedef struct {
    uint32_t handle;
    uint32_t seg_cur, seg_end;  /* bump area of the current segment */
    AddrList free[NCLASS];
} Heap;

static Heap *heaps;
static size_t nheaps;

static int class_of(uint32_t cap)
{
    if (cap <= 1024)
        return (int)((cap + 15) / 16) - 1;
    int c = 64;
    for (uint32_t s = 2048; s < cap; s <<= 1)
        c++;
    return c;
}

static uint32_t class_cap(int c)
{
    return c < 64 ? (uint32_t)(c + 1) * 16 : 2048u << (c - 64);
}

static bool valid_block(uint32_t p)
{
    return p >= REGION_LO + HDR && p < REGION_HI;
}

static void set_hdr(uint32_t p, uint32_t size, uint32_t cap, uint32_t big_cap, uint32_t heap)
{
    WD(p - 16, size);
    WD(p - 12, cap);
    WD(p - 8, MAGIC | (heap << 24));
    WD(p - 4, big_cap);
}

/* a live block's header; cap 0 marks a region of its own, whose capacity is
 * in big_cap */
static bool block_header(uint32_t p, uint32_t *size, uint32_t *cap, uint32_t *big_cap, uint32_t *heap)
{
    if (!valid_block(p))
        return false;
    uint32_t w = RD(p - 8);
    if ((w & 0x00ffffffu) != MAGIC)
        return false;
    *heap = w >> 24;
    *size = RD(p - 16);
    *cap = RD(p - 12);
    *big_cap = RD(p - 4);
    return *heap < nheaps && (*cap == 0 || *cap <= BIG);
}

static Heap *heap_of(uint32_t handle)
{
    for (size_t i = 0; i < nheaps; i++)
        if (heaps[i].handle == handle)
            return &heaps[i];
    return NULL;
}

uint32_t heap_create(void)
{
    if (nheaps == 255)
        fatal("more than 255 heaps");
    heaps = realloc(heaps, (nheaps + 1) * sizeof *heaps);
    Heap *h = &heaps[nheaps];
    memset(h, 0, sizeof *h);
    /* a handle that is a real guest address, as the game may compare it
     * or pass it around; nothing is stored there */
    h->handle = 0x00f00000u + (uint32_t)nheaps * 0x10;
    nheaps++;
    return h->handle;
}

uint32_t process_heap(void)
{
    if (!nheaps)
        heap_create();
    return heaps[0].handle;
}

uint32_t heap_alloc(uint32_t handle, uint32_t size, bool zero)
{
    Heap *h = heap_of(handle);
    if (!h)
        return 0;
    uint32_t idx = (uint32_t)(h - heaps);
    if (size > 0xffffffffu - HDR)
        return 0;
    if (size >= BIG - HDR) {
        uint32_t r = region_alloc(0, size + HDR);
        if (!r)
            return 0;
        uint64_t need = (uint64_t)size + HDR;
        uint32_t capacity = (uint32_t)((need + UNIT - 1) / UNIT * UNIT - HDR);
        set_hdr(r + HDR, size, 0, capacity, idx);
        return r + HDR;
    }
    int c = class_of(size ? size : 1);
    uint32_t cap = class_cap(c);
    AddrList *fl = &h->free[c];
    uint32_t p;
    if (fl->n) {
        p = fl->v[--fl->n];
        if (zero)
            memset(MEM_PTR(p), 0, cap);
    } else {
        if (h->seg_end - h->seg_cur < cap + HDR) {
            uint32_t s = region_alloc(0, SEGMENT);
            if (!s)
                return 0;
            h->seg_cur = s;
            h->seg_end = s + SEGMENT;
        }
        p = h->seg_cur + HDR;
        h->seg_cur += cap + HDR;
    }
    set_hdr(p, size, cap, 0, idx);
    return p;
}

bool heap_free(uint32_t handle, uint32_t p)
{
    uint32_t size, cap, big_cap, idx;
    Heap *h = heap_of(handle);
    if (!p)
        return true;
    if (!h || !block_header(p, &size, &cap, &big_cap, &idx) || idx != (uint32_t)(h - heaps))
        return false;
    if (!cap) {
        if (!region_free(p - HDR))
            return false;
    } else {
        int c = class_of(cap);
        if (class_cap(c) != cap)
            return false;
        AddrList *fl = &h->free[c];
        if (fl->n == fl->cap) {
            fl->cap = fl->cap ? fl->cap * 2 : 64;
            fl->v = realloc(fl->v, fl->cap * sizeof *fl->v);
        }
        fl->v[fl->n++] = p;
    }
    WD(p - 8, 0);               /* a second free is no live block any more */
    return true;
}

uint32_t heap_size(uint32_t handle, uint32_t p)
{
    uint32_t size, cap, big_cap, idx;
    (void)handle;
    return block_header(p, &size, &cap, &big_cap, &idx) ? size : 0xffffffffu;
}

uint32_t heap_realloc(uint32_t handle, uint32_t p, uint32_t size, bool zero)
{
    uint32_t old, cap, big_cap, idx;
    Heap *h = heap_of(handle);
    if (!p)
        return heap_alloc(handle, size, zero);
    if (!h || !block_header(p, &old, &cap, &big_cap, &idx) || idx != (uint32_t)(h - heaps))
        return 0;
    if ((cap && old > cap) || (!cap && old > big_cap))
        return 0;
    if (cap && size <= cap) {
        if (zero && size > old)
            memset(MEM_PTR(p) + old, 0, size - old);
        WD(p - 16, size);
        return p;
    }
    uint32_t q = heap_alloc(handle, size, zero);
    if (!q)
        return 0;
    uint32_t copy = old < size ? old : size;
    if (cap && copy > cap)
        copy = cap;
    if (!cap && copy > big_cap)
        copy = big_cap;
    memcpy(MEM_PTR(q), MEM_PTR(p), copy);
    heap_free(handle, p);
    return q;
}

bool heap_resize(uint32_t p, uint32_t size)
{
    uint32_t old, cap, big_cap, idx;
    if (!block_header(p, &old, &cap, &big_cap, &idx) || !cap || size > cap)
        return false;
    WD(p - 16, size);
    return true;
}

uint32_t guest_alloc(uint32_t size)
{
    uint32_t p = heap_alloc(process_heap(), size, true);
    if (!p)
        fatal("out of guest memory (%u bytes)", size);
    return p;
}

void guest_free(uint32_t p)
{
    if (p && !heap_free(process_heap(), p))
        fatal("guest_free: 0x%08x is not a guest allocation", p);
}

uint32_t guest_strdup(const char *s)
{
    uint32_t n = (uint32_t)strlen(s) + 1, p = guest_alloc(n);
    memcpy(MEM_PTR(p), s, n);
    return p;
}

const char *gstr(uint32_t p)
{
    return p ? (const char *)MEM_PTR(p) : "(null)";
}

void gstrcpy(uint32_t dst, const char *src)
{
    memcpy(MEM_PTR(dst), src, strlen(src) + 1);
}
