/* The menu pictures of the player's copy, for the launcher window
 * (docs/game-notes.md, Menu pictures). Nothing of them comes with the
 * program: they are read from the game folder each time the window opens.
 *
 * The pictures are in Gfx/0.gfx; where each starts and which palette it
 * uses say 0.gil and 0.pil, the palettes are in 0.pa6 (RGB565), and those
 * three lie in gfx.lib, the archive the game falls back to for files
 * missing from Gfx/. A picture has a 12-byte head (width, height, a type
 * at byte 8) and then either raw palette indexes (type 0x20, the big
 * backgrounds) or packed ones (type 1: 0x00 n is n transparent pixels,
 * 0x01 n n shadow pixels, 0x01 0x00 the end, the rest transparent; any
 * other byte is a palette index). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../recomp/recomp.h"
#include "launcher.h"
#include "rt.h"

static FILE *gfx;
static uint8_t *gil, *pil, *pa6;
static uint32_t gil_n, pil_n, pa6_n;

static uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }

/* A file of gfx.lib (S4_Main 0x59cf60): the directory's offset is the
 * file's last word; there a head of six words (size, version 0x1000, the
 * sizes and counts of the folder and file name blocks), the two blocks of
 * names, then 24 bytes per file: offset, stored size, size, folder, flags
 * at 0x10 (bit 0: packed, which the files here never are) and a checksum. */
static uint8_t *lib_file(FILE *f, const char *name, uint32_t *size)
{
    uint8_t w[24];
    if (fseek(f, -4, SEEK_END) || fread(w, 1, 4, f) != 4)
        return NULL;
    uint32_t dir = le32(w);
    if (fseek(f, (long)dir, SEEK_SET) || fread(w, 1, 24, f) != 24 || le32(w + 4) != 0x1000)
        return NULL;
    uint32_t dirs_size = le32(w + 8), names_size = le32(w + 16), count = le32(w + 20);
    uint8_t *names = malloc(names_size + 1), *ent = malloc((size_t)count * 24);
    uint8_t *data = NULL;
    if (!names || !ent || fseek(f, (long)(dir + 24 + dirs_size), SEEK_SET) ||
        fread(names, 1, names_size, f) != names_size || fread(ent, 24, count, f) != count)
        goto out;
    names[names_size] = 0;
    const char *n = (const char *)names;
    for (uint32_t i = 0; i < count && n < (const char *)names + names_size; i++, n += strlen(n) + 1) {
        if (strcmp(n, name))
            continue;
        const uint8_t *e = ent + 24 * i;
        if (le32(e + 0x10) & 1)
            break;                  /* packed: the launcher has no unpacker */
        *size = le32(e + 8);
        if (!(data = malloc(*size)) || fseek(f, (long)le32(e), SEEK_SET) || fread(data, 1, *size, f) != *size) {
            free(data);
            data = NULL;
        }
        break;
    }
out:
    free(names);
    free(ent);
    return data;
}

bool pictures_open(const char *game_dir)
{
    pictures_close();
    char *lib_path = find_file(game_dir, "gfx.lib");
    char *gfx_dir = find_file(game_dir, "Gfx");
    char *gfx_path = gfx_dir ? find_file(gfx_dir, "0.gfx") : NULL;
    FILE *lib = lib_path ? fopen(lib_path, "rb") : NULL;
    gfx = gfx_path ? fopen(gfx_path, "rb") : NULL;
    if (lib) {
        gil = lib_file(lib, "0.gil", &gil_n);
        pil = lib_file(lib, "0.pil", &pil_n);
        pa6 = lib_file(lib, "0.pa6", &pa6_n);
        fclose(lib);
    }
    free(lib_path);
    free(gfx_dir);
    free(gfx_path);
    if (!gfx || !gil || !pil || !pa6 || gil_n != pil_n || gil_n < 0x18) {
        rt_log("launcher: the game's menu pictures cannot be read, drawing my own");
        pictures_close();
        return false;
    }
    return true;
}

void pictures_close(void)
{
    if (gfx)
        fclose(gfx);
    gfx = NULL;
    free(gil);
    free(pil);
    free(pa6);
    gil = pil = pa6 = NULL;
}

static uint32_t argb(uint16_t v)
{
    uint32_t r = v >> 11 & 31, g = v >> 5 & 63, b = v & 31;
    return 0xff000000u | (r << 3 | r >> 2) << 16 | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2);
}

/* the colours where the game draws other pictures: magenta, and white on
 * the panels of the pages */
#define KEY_MAGENTA 0xf81f
#define KEY_WHITE 0xffff

bool picture_load(int index, Picture *p)
{
    memset(p, 0, sizeof *p);
    uint32_t n = (gil_n - 0x14) / 4;
    if (!gfx || index < 0 || (uint32_t)index >= n)
        return false;
    uint32_t off = le32(gil + 0x14 + 4 * index), pal = le32(pil + 0x14 + 4 * index);
    uint32_t end = (uint32_t)index + 1 < n ? le32(gil + 0x14 + 4 * (index + 1)) : 0;
    uint8_t head[12];
    if (fseek(gfx, (long)off, SEEK_SET) || fread(head, 1, 12, gfx) != 12)
        return false;
    int w = le16(head), h = le16(head + 2), type = head[8];
    if (w <= 0 || h <= 0 || w > 2048 || h > 2048 || pal + 512 > pa6_n)
        return false;
    size_t raw = (size_t)w * h, len = type == 0x20 ? raw : end > off + 12 ? end - off - 12 : 0;
    uint8_t *src = len ? malloc(len) : NULL;
    p->argb = calloc(raw, 4);
    if (!src || !p->argb || fread(src, 1, len, gfx) != len) {
        free(src);
        free(p->argb);
        p->argb = NULL;
        return false;
    }
    const uint8_t *colours = pa6 + pal;
    if (type == 0x20) {
        for (size_t i = 0; i < raw; i++) {
            uint16_t v = le16(colours + 2 * src[i]);
            p->argb[i] = v == KEY_MAGENTA || v == KEY_WHITE ? 0 : argb(v);
        }
    } else {
        size_t i = 0, k = 0;
        while (k < len && i < raw) {
            uint8_t b = src[k++];
            if (b > 1) {
                p->argb[i++] = argb(le16(colours + 2 * b));
                continue;
            }
            if (k >= len)
                break;
            uint8_t count = src[k++];
            if (b == 1 && !count)
                break;
            for (uint8_t c = 0; c < count && i < raw; c++, i++)
                p->argb[i] = b ? 0x80000000u : 0;   /* shadow: half dark */
        }
    }
    free(src);
    p->w = w;
    p->h = h;
    return true;
}

void picture_free(Picture *p)
{
    free(p->argb);
    p->argb = NULL;
}

/* q over p at x, y, by q's alpha */
void picture_draw(Picture *p, const Picture *q, int x, int y)
{
    for (int j = 0; j < q->h; j++) {
        if (y + j < 0 || y + j >= p->h)
            continue;
        for (int i = 0; i < q->w; i++) {
            if (x + i < 0 || x + i >= p->w)
                continue;
            uint32_t s = q->argb[(size_t)j * q->w + i], *d = &p->argb[(size_t)(y + j) * p->w + x + i];
            uint32_t a = s >> 24;
            if (a == 0xff)
                *d = s;
            else if (a) {
                uint32_t out = 0xff000000u;
                for (int sh = 0; sh < 24; sh += 8) {
                    uint32_t sc = s >> sh & 0xff, dc = *d >> sh & 0xff;
                    out |= ((sc * a + dc * (255 - a)) / 255) << sh;
                }
                *d = out;
            }
        }
    }
}
