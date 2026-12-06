/* USER32: what the game needs before it has a window. */
#include <stdio.h>
#include <string.h>

#include "rt.h"

/* wsprintf's format language with the arguments on the guest stack at
 * args: %[-][#][0][width][.prec][h|l]c|C|d|i|u|x|X|s|S|%, no floating point.
 * Writes at most 1024 bytes with the terminator, as wsprintf does. Returns
 * the length. */
static uint32_t guest_format(uint32_t out, const char *fmt, uint32_t args)
{
    char buf[1025];
    size_t o = 0;
    for (const char *f = fmt; *f && o < 1024; f++) {
        if (*f != '%') {
            buf[o++] = *f;
            continue;
        }
        char spec[32] = "%";
        size_t s = 1;
        f++;
        while (*f && strchr("-#0", *f) && s < 8)
            spec[s++] = *f++;
        while (*f >= '0' && *f <= '9' && s < 16)
            spec[s++] = *f++;
        if (*f == '.') {
            spec[s++] = *f++;
            while (*f >= '0' && *f <= '9' && s < 24)
                spec[s++] = *f++;
        }
        bool wide = false;
        if (*f == 'l' || *f == 'h') {
            wide = *f == 'l';
            f++;
        }
        char tmp[1100];
        int n;
        switch (*f) {
        case '%':
            buf[o++] = '%';
            continue;
        case 'c':
        case 'C':
            spec[s++] = 'c';
            spec[s] = 0;
            n = snprintf(tmp, sizeof tmp, spec, (int)(uint8_t)RD(args));
            args += 4;
            break;
        case 'd':
        case 'i':
            spec[s++] = 'd';
            spec[s] = 0;
            n = snprintf(tmp, sizeof tmp, spec, (int32_t)RD(args));
            args += 4;
            break;
        case 'u':
        case 'x':
        case 'X':
            spec[s++] = *f;
            spec[s] = 0;
            n = snprintf(tmp, sizeof tmp, spec, RD(args));
            args += 4;
            break;
        case 's':
        case 'S': {
            uint32_t p = RD(args);
            args += 4;
            char text[1025];
            size_t k = 0;
            if (wide || *f == 'S') {
                for (; p && k < 1024 && RW(p + 2 * k); k++)
                    text[k] = (char)RW(p + 2 * k);
            } else {
                for (; p && k < 1024 && RB(p + k); k++)
                    text[k] = (char)RB(p + k);
            }
            text[k] = 0;
            spec[s++] = 's';
            spec[s] = 0;
            n = snprintf(tmp, sizeof tmp, spec, p ? text : "(null)");
            break;
        }
        default:
            fatal("wsprintf format \"%s\": unknown conversion %%%c", fmt, *f ? *f : '?');
        }
        for (int k = 0; k < n && o < 1024; k++)
            buf[o++] = tmp[k];
        if (!*f)
            break;
    }
    buf[o] = 0;
    memcpy(MEM + out, buf, o + 1);
    return (uint32_t)o;
}

static void u_wsprintfA(void)
{
    /* cdecl: the caller pops the arguments */
    RET_CDECL(guest_format(ARG(0), gstr(ARG(1)), ESP + 12));
}

static void u_wvsprintfA(void)
{
    RET_STD(3, guest_format(ARG(0), gstr(ARG(1)), ARG(2)));
}

static void u_MessageBoxA(void)
{
    /* nobody to ask in a headless run: log it and answer OK */
    rt_log("MessageBox \"%s\": %s", ARG(2) ? gstr(ARG(2)) : "", gstr(ARG(1)));
    RET_STD(4, 1);              /* IDOK */
}

/* ---- icons and cursors: a handle remembers its resource ---- */

typedef struct {
    uint32_t module, id;        /* module 0: a system icon or cursor (IDI_*, IDC_*) */
    bool cursor;
} UserObject;

#define MAX_USER_OBJECTS 64
#define HICON_BASE 0x00020010u
static UserObject user_objects[MAX_USER_OBJECTS];
static uint32_t nuser_objects;

/* type 14 is RT_GROUP_ICON, 12 RT_GROUP_CURSOR */
static uint32_t load_user_object(uint32_t module, uint32_t id, bool cursor)
{
    const char *what = cursor ? "cursor" : "icon";
    if (module && !module_resource(module, cursor ? 12 : 14, id, NULL)) {
        rt_log("Load%s: %s 0x%x not in %s", cursor ? "Cursor" : "Icon", what, id, module_name_at(module));
        win_set_last_error(cursor ? 1402 : 1813);   /* ERROR_INVALID_CURSOR_HANDLE, ERROR_RESOURCE_TYPE_NOT_FOUND */
        return 0;
    }
    if (!module && (id < 0x7f00 || id > 0x7f8a))
        fatal("Load%s: system %s %u unknown, called from 0x%08x", cursor ? "Cursor" : "Icon", what, id, RD(ESP));
    for (uint32_t i = 0; i < nuser_objects; i++)
        if (user_objects[i].module == module && user_objects[i].id == id && user_objects[i].cursor == cursor)
            return HICON_BASE + 4 * i;
    if (nuser_objects == MAX_USER_OBJECTS)
        fatal("more than %d icons and cursors", MAX_USER_OBJECTS);
    user_objects[nuser_objects] = (UserObject){module, id, cursor};
    LOGV("Load%s(%s, 0x%x) = 0x%08x", cursor ? "Cursor" : "Icon", module ? module_name_at(module) : "system", id,
         HICON_BASE + 4 * nuser_objects);
    return HICON_BASE + 4 * nuser_objects++;
}

static void u_LoadIconA(void)
{
    if (ARG(1) >= 0x10000)
        fatal("LoadIconA by name (\"%s\"), called from 0x%08x", gstr(ARG(1)), RD(ESP));
    RET_STD(2, load_user_object(ARG(0), ARG(1), false));
}

static void u_LoadCursorA(void)
{
    if (ARG(1) >= 0x10000)
        fatal("LoadCursorA by name (\"%s\"), called from 0x%08x", gstr(ARG(1)), RD(ESP));
    RET_STD(2, load_user_object(ARG(0), ARG(1), true));
}

/* LoadBitmapA(instance, name): an RT_BITMAP (2) resource as a bitmap */
static void u_LoadBitmapA(void)
{
    uint32_t module = ARG(0), name = ARG(1);
    if (!module)
        fatal("LoadBitmapA of a system bitmap (%u), called from 0x%08x", name, RD(ESP));
    uint32_t dib = module_resource(module, 2, name, NULL);
    if (!dib) {
        rt_log("LoadBitmapA: bitmap %s not in %s", name < 0x10000 ? "(id)" : gstr(name), module_name_at(module));
        win_set_last_error(1814);   /* ERROR_RESOURCE_NAME_NOT_FOUND */
        RET_STD(2, 0);
        return;
    }
    uint32_t h = gdi_bitmap_from_dib(dib);
    LOGV("LoadBitmapA(%s, 0x%x) = 0x%08x", module_name_at(module), name, h);
    RET_STD(2, h);
}

/* LoadImageA(instance, name, type, cx, cy, flags): bitmaps from a file
 * or a resource. The game's slideshow screen (CStateSlideshow) asks for
 * upsell0.bmp..upsell9.bmp from the current folder; the GOG version ships
 * none, so the screen is skipped. */
static void u_LoadImageA(void)
{
    uint32_t module = ARG(0), name = ARG(1), type = ARG(2), flags = ARG(5);
    if (type != 0 || ARG(3) || ARG(4) || (flags & ~0x10u))   /* IMAGE_BITMAP, LR_LOADFROMFILE */
        fatal("LoadImageA type %u, %ux%u, flags 0x%x, called from 0x%08x", type, ARG(3), ARG(4), flags, RD(ESP));
    if (!(flags & 0x10)) {
        uint32_t dib = module_resource(module, 2, name, NULL);
        uint32_t h = dib ? gdi_bitmap_from_dib(dib) : 0;
        if (!h)
            win_set_last_error(1814);   /* ERROR_RESOURCE_NAME_NOT_FOUND */
        RET_STD(6, h);
        return;
    }
    const char *path = gstr(name);
    char host[700];
    FILE *f = vfs_lookup(path, host, sizeof host) ? fopen(host, "rb") : NULL;
    LOGV("LoadImageA(\"%s\") %s", path, f ? host : "not found");
    if (!f) {
        win_set_last_error(2);          /* ERROR_FILE_NOT_FOUND */
        RET_STD(6, 0);
        return;
    }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint32_t buf = size > 14 ? heap_alloc(process_heap(), (uint32_t)size, false) : 0;
    bool ok = buf && fread(MEM + buf, 1, (size_t)size, f) == (size_t)size && RB(buf) == 'B' && RB(buf + 1) == 'M';
    fclose(f);
    if (!ok)
        fatal("LoadImageA: %s is not a bitmap file", host);
    /* BITMAPFILEHEADER (14 bytes), then the DIB as in a resource */
    uint32_t h = gdi_bitmap_from_dib(buf + 14);
    heap_free(process_heap(), buf);
    RET_STD(6, h);
}

const NativeExport user32_exports[] = {
    {"user32", "LoadImageA", u_LoadImageA},
    {"user32", "LoadBitmapA", u_LoadBitmapA},
    {"user32", "LoadIconA", u_LoadIconA},
    {"user32", "LoadCursorA", u_LoadCursorA},
    {"user32", "wsprintfA", u_wsprintfA},
    {"user32", "wvsprintfA", u_wvsprintfA},
    {"user32", "MessageBoxA", u_MessageBoxA},
    {NULL, NULL, NULL},
};
