/* VERSION: version resources of the loaded modules. The game reads its own
 * file version (GetFileVersionInfoA on its path, then VerQueryValueA of
 * "\"). Files that are not loaded modules have no version here. */
#include <string.h>

#include "rt.h"

/* the RT_VERSION resource of the module mapped at base: guest address and
 * size, 0 if none */
static uint32_t version_resource(uint32_t base, uint32_t *size)
{
    uint32_t nt = base + RD(base + 0x3c);
    uint32_t rsrc = RD(nt + 0x78 + 8 * 2);
    if (!rsrc)
        return 0;
    uint32_t dir = base + rsrc;
    /* three levels: type, name, language; take the first name and language */
    uint32_t level = dir;
    for (int depth = 0; depth < 3; depth++) {
        uint16_t named = RW(level + 12), ids = RW(level + 14);
        uint32_t e = level + 16, found = 0;
        for (uint32_t i = 0; i < (uint32_t)named + ids; i++, e += 8)
            if (depth > 0 || (i >= named && RD(e) == 16)) {     /* RT_VERSION */
                found = RD(e + 4);
                break;
            }
        if (!found)
            return 0;
        if (depth < 2) {
            if (!(found & 0x80000000u))
                return 0;
            level = dir + (found & 0x7fffffffu);
        } else {
            uint32_t data = dir + found;
            *size = RD(data + 4);
            return base + RD(data);
        }
    }
    return 0;
}

/* the module whose guest path (GetModuleFileNameA) is path */
static uint32_t module_for_path(const char *path)
{
    const char *base = path;
    for (const char *p = path; *p; p++)
        if (*p == '\\' || *p == '/')
            base = p + 1;
    return module_by_name(base);
}

static void v_GetFileVersionInfoSizeA(void)
{
    uint32_t handle = ARG(1), size = 0;
    uint32_t m = module_for_path(gstr(ARG(0)));
    if (handle)
        WD(handle, 0);
    if (!m || !version_resource(m, &size)) {
        win_set_last_error(1813);   /* ERROR_RESOURCE_TYPE_NOT_FOUND */
        RET_STD(2, 0);
        return;
    }
    RET_STD(2, size);
}

static void v_GetFileVersionInfoA(void)
{
    uint32_t len = ARG(2), data = ARG(3), size = 0;
    uint32_t m = module_for_path(gstr(ARG(0)));
    uint32_t res = m ? version_resource(m, &size) : 0;
    if (!res) {
        win_set_last_error(1813);
        RET_STD(4, 0);
        return;
    }
    memcpy(MEM + data, MEM + res, size < len ? size : len);
    RET_STD(4, 1);
}

/* VS_VERSIONINFO node: wLength, wValueLength, wType, key (UTF-16), value
 * and children, each 4-aligned */
static uint32_t node_key_end(uint32_t node)
{
    uint32_t k = node + 6;
    while (RW(k))
        k += 2;
    return k + 2;
}

static bool key_is(uint32_t node, const char *name, size_t n)
{
    uint32_t k = node + 6;
    for (size_t i = 0; i < n; i++, k += 2) {
        uint16_t c = RW(k);
        if (!c || (c | 0x20) != ((unsigned char)name[i] | 0x20))
            return false;
    }
    return RW(k) == 0;
}

static void v_VerQueryValueA(void)
{
    uint32_t block = ARG(0), out = ARG(2), outlen = ARG(3);
    const char *sub = gstr(ARG(1));
    uint32_t node = block;
    while (*sub) {
        while (*sub == '\\')
            sub++;
        if (!*sub)
            break;
        size_t n = strcspn(sub, "\\");
        uint32_t end = node + RW(node);
        /* wValueLength counts characters for text values, bytes otherwise */
        uint32_t value_bytes = RW(node + 4) == 1 ? 2u * RW(node + 2) : RW(node + 2);
        uint32_t child = (((node_key_end(node) + 3) & ~3u) + value_bytes + 3) & ~3u;
        uint32_t found = 0;
        while (child < end && RW(child)) {
            if (key_is(child, sub, n)) {
                found = child;
                break;
            }
            child = (child + RW(child) + 3) & ~3u;
        }
        if (!found) {
            RET_STD(4, 0);
            return;
        }
        node = found;
        sub += n;
    }
    uint32_t value = (node_key_end(node) + 3) & ~3u;
    uint32_t vlen = RW(node + 2);
    if (RW(node + 4) == 1 && node != block) {
        /* a text value: the A function hands out a Latin-1 copy */
        char text[512];
        uint32_t i = 0;
        for (; i + 1 < sizeof text && i < vlen && RW(value + 2 * i); i++)
            text[i] = (char)RW(value + 2 * i);
        text[i] = 0;
        value = guest_strdup(text);
        vlen = i + 1;
    }
    WD(out, value);
    WD(outlen, vlen);
    RET_STD(4, vlen != 0);
}

const NativeExport version_exports[] = {
    {"version", "GetFileVersionInfoSizeA", v_GetFileVersionInfoSizeA},
    {"version", "GetFileVersionInfoA", v_GetFileVersionInfoA},
    {"version", "VerQueryValueA", v_VerQueryValueA},
    {NULL, NULL, NULL},
};
