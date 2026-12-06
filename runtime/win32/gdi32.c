/* GDI32: bitmaps, device contexts, fonts and the text the game draws.
 *
 * GfxEngine turns bitmap resources into masks through a memory DC and
 * GetPixel; GuiEngine2 writes every menu text with GDI fonts into
 * DirectDraw surfaces (docs/game-notes.md, Graphics start). Objects live
 * in host tables; a bitmap's pixels are in guest memory.
 *
 * Device-dependent bitmaps (LoadBitmapA, CreateCompatibleBitmap) are kept
 * as 32-bit 0x00RRGGBB, so GetPixel returns their colors exactly. On a
 * 16-bit desktop Windows would round them to 565 first.
 *
 * Fonts: the game asks for Arial only. Liberation Sans, built into the
 * program, has the same metrics, so text lays out as on Windows. Arial
 * comes in a regular and a bold face; Windows maps every other weight to
 * the nearer one, and so does this. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "stb_truetype.h"
#pragma GCC diagnostic pop

#include "rt.h"

extern const unsigned char font_sans_regular[], font_sans_bold[];

enum { G_FREE, G_BITMAP, G_DC, G_FONT };
enum { DC_MEMORY, DC_SURFACE, DC_WINDOW };
enum { CP_1252, CP_1250, CP_1251, CP_COUNT };

typedef struct {
    int kind;
    /* G_BITMAP */
    int w, h;
    uint32_t bits;              /* guest memory, top-down rows of 0x00RRGGBB */
    /* G_DC */
    int target;
    uint32_t bitmap;            /* DC_MEMORY: selected bitmap, or the 1x1 default */
    uint32_t pixels, pitch;     /* DC_SURFACE: RGB565 pixels of the surface */
    int sw, sh;
    uint32_t hwnd;              /* DC_WINDOW */
    uint32_t font, text_color, bk_color, bk_mode, text_align;
    /* G_FONT */
    int height, weight, quality;
    int codepage;               /* CP_1252, CP_1250 or CP_1251, from the charset */
    bool italic, underline;
    float scale;
    int ascent, descent;
} GdiObject;

#define MAX_GDI 1024
#define GDI_BASE 0x00300010u
static GdiObject gdi[MAX_GDI];
static uint32_t default_bitmap, system_font;

static const char *const kind_name[] = {"free", "bitmap", "DC", "font"};

static uint32_t gdi_new(int kind)
{
    for (uint32_t i = 0; i < MAX_GDI; i++)
        if (gdi[i].kind == G_FREE) {
            gdi[i] = (GdiObject){.kind = kind};
            return GDI_BASE + 4 * i;
        }
    fatal("more than %d GDI objects", MAX_GDI);
}

static int gdi_kind(uint32_t h)
{
    uint32_t i = (h - GDI_BASE) / 4;
    return h >= GDI_BASE && (h - GDI_BASE) % 4 == 0 && i < MAX_GDI ? gdi[i].kind : G_FREE;
}

static GdiObject *gdi_get(uint32_t h, int kind, const char *fn)
{
    if (gdi_kind(h) != kind)
        fatal("%s: 0x%08x is not a GDI %s, called from 0x%08x", fn, h, kind_name[kind], RD(ESP));
    return &gdi[(h - GDI_BASE) / 4];
}

static uint32_t new_bitmap(int w, int h)
{
    uint32_t hb = gdi_new(G_BITMAP);
    GdiObject *b = gdi_get(hb, G_BITMAP, "bitmap");
    b->w = w;
    b->h = h;
    b->bits = heap_alloc(process_heap(), (uint32_t)(w * h * 4), true);
    if (!b->bits)
        fatal("out of guest memory for a %dx%d bitmap", w, h);
    return hb;
}

/* A DIB (BITMAPINFOHEADER, color table, bits) as a new device-dependent
 * bitmap: what LoadBitmapA makes of an RT_BITMAP resource. */
uint32_t gdi_bitmap_from_dib(uint32_t bi)
{
    uint32_t hsize = RD(bi);
    int32_t w = (int32_t)RD(bi + 4), h = (int32_t)RD(bi + 8);
    uint16_t bpp = RW(bi + 14);
    uint32_t compression = RD(bi + 16), used = RD(bi + 32);
    if (hsize < 40 || w <= 0 || h == 0 || compression != 0)
        fatal("bitmap: header %u, %dx%d, compression %u", hsize, w, h, compression);
    bool topdown = h < 0;
    if (topdown)
        h = -h;
    uint32_t ncolors = bpp <= 8 ? (used ? used : 1u << bpp) : 0;
    uint32_t colors = bi + hsize, data = colors + 4 * ncolors;
    uint32_t stride = (((uint32_t)w * bpp + 31) / 32) * 4;
    uint32_t hb = new_bitmap(w, h);
    GdiObject *b = gdi_get(hb, G_BITMAP, "bitmap");
    for (int y = 0; y < h; y++) {
        uint32_t row = data + stride * (uint32_t)(topdown ? y : h - 1 - y);
        for (int x = 0; x < w; x++) {
            uint32_t rgb;
            if (bpp <= 8) {
                uint32_t bit = (uint32_t)x * bpp;
                uint32_t idx = (RB(row + bit / 8) >> (8 - bpp - bit % 8)) & ((1u << bpp) - 1);
                rgb = RD(colors + 4 * idx) & 0xffffff;          /* RGBQUAD is B, G, R */
            } else if (bpp == 24) {
                uint32_t p = row + 3 * (uint32_t)x;
                rgb = RB(p) | (uint32_t)RB(p + 1) << 8 | (uint32_t)RB(p + 2) << 16;
            } else if (bpp == 32) {
                rgb = RD(row + 4 * (uint32_t)x) & 0xffffff;
            } else {
                fatal("bitmap with %u bits per pixel", bpp);
            }
            WD(b->bits + 4 * (uint32_t)(y * w + x), rgb);
        }
    }
    return hb;
}

/* ---- device contexts ---- */

static uint32_t new_dc(int target)
{
    if (!system_font) {
        /* the stock font a fresh DC has; nobody draws with it so far */
        system_font = gdi_new(G_FONT);
        GdiObject *f = gdi_get(system_font, G_FONT, "font");
        f->height = 16;
        f->weight = 700;
    }
    uint32_t hdc = gdi_new(G_DC);
    GdiObject *dc = gdi_get(hdc, G_DC, "DC");
    dc->target = target;
    dc->font = system_font;
    dc->bk_color = 0xffffff;
    dc->bk_mode = 2;            /* OPAQUE */
    return hdc;
}

/* A DC drawing into an RGB565 DirectDraw surface (GetDC of a surface) */
uint32_t gdi_surface_dc(uint32_t pixels, uint32_t pitch, int w, int h)
{
    uint32_t hdc = new_dc(DC_SURFACE);
    GdiObject *dc = gdi_get(hdc, G_DC, "DC");
    dc->pixels = pixels;
    dc->pitch = pitch;
    dc->sw = w;
    dc->sh = h;
    return hdc;
}

/* False if hdc is not a DC of that surface (ReleaseDC of a surface) */
bool gdi_release_surface_dc(uint32_t hdc, uint32_t pixels)
{
    if (gdi_kind(hdc) != G_DC)
        return false;
    GdiObject *dc = &gdi[(hdc - GDI_BASE) / 4];
    if (dc->target != DC_SURFACE || dc->pixels != pixels)
        return false;
    dc->kind = G_FREE;
    return true;
}

/* The pixels a DC draws into */
typedef struct {
    uint32_t base, pitch;
    int w, h, bpp;              /* bpp 32 (0x00RRGGBB) or 16 (RGB565) */
} Target;

static Target dc_target(GdiObject *dc, const char *fn)
{
    if (dc->target == DC_SURFACE)
        return (Target){dc->pixels, dc->pitch, dc->sw, dc->sh, 16};
    if (dc->target == DC_MEMORY) {
        GdiObject *b = gdi_get(dc->bitmap, G_BITMAP, fn);
        return (Target){b->bits, (uint32_t)b->w * 4, b->w, b->h, 32};
    }
    fatal("%s into a window DC, called from 0x%08x", fn, RD(ESP));
}

static uint32_t get_rgb(const Target *t, int x, int y)
{
    if (t->bpp == 32)
        return RD(t->base + (uint32_t)y * t->pitch + 4 * (uint32_t)x);
    uint32_t p = RW(t->base + (uint32_t)y * t->pitch + 2 * (uint32_t)x);
    uint32_t r = p >> 11 & 31, g = p >> 5 & 63, b = p & 31;
    return (r << 3 | r >> 2) << 16 | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2);
}

static void put_rgb(const Target *t, int x, int y, uint32_t rgb)
{
    if (t->bpp == 32)
        WD(t->base + (uint32_t)y * t->pitch + 4 * (uint32_t)x, rgb & 0xffffff);
    else
        WW(t->base + (uint32_t)y * t->pitch + 2 * (uint32_t)x,
           (uint16_t)((rgb >> 8 & 0xf800) | (rgb >> 5 & 0x07e0) | (rgb >> 3 & 0x001f)));
}

/* COLORREF is 0x00BBGGRR */
static uint32_t colorref_rgb(uint32_t c) { return (c & 0xff) << 16 | (c & 0xff00) | (c >> 16 & 0xff); }

/* CreateCompatibleDC(dc): a memory DC with a 1x1 bitmap selected */
static void g_CreateCompatibleDC(void)
{
    if (ARG(0) && gdi_kind(ARG(0)) != G_DC)
        fatal("CreateCompatibleDC of 0x%08x, called from 0x%08x", ARG(0), RD(ESP));
    if (!default_bitmap)
        default_bitmap = new_bitmap(1, 1);
    uint32_t hdc = new_dc(DC_MEMORY);
    gdi_get(hdc, G_DC, "CreateCompatibleDC")->bitmap = default_bitmap;
    RET_STD(1, hdc);
}

static void g_DeleteDC(void)
{
    GdiObject *dc = gdi_get(ARG(0), G_DC, "DeleteDC");
    if (dc->target != DC_MEMORY)
        fatal("DeleteDC of a DC from GetDC, called from 0x%08x", RD(ESP));
    dc->kind = G_FREE;
    RET_STD(1, 1);
}

/* GetDC(hwnd): a DC of a window, or of the screen for NULL. The game only
 * queries these (GetDeviceCaps, font creation); drawing into one stops. */
static void u_GetDC(void)
{
    uint32_t hdc = new_dc(DC_WINDOW);
    gdi_get(hdc, G_DC, "GetDC")->hwnd = ARG(0);
    RET_STD(1, hdc);
}

static void u_ReleaseDC(void)
{
    GdiObject *dc = gdi_get(ARG(1), G_DC, "ReleaseDC");
    if (dc->target != DC_WINDOW)
        fatal("ReleaseDC of a DC not from GetDC, called from 0x%08x", RD(ESP));
    dc->kind = G_FREE;
    RET_STD(2, 1);
}

/* GetDeviceCaps(dc, index): a 96 dpi screen in the 16-bit display mode */
static void g_GetDeviceCaps(void)
{
    gdi_get(ARG(0), G_DC, "GetDeviceCaps");
    uint32_t v;
    switch (ARG(1)) {
    case 12: v = 16; break;             /* BITSPIXEL */
    case 14: v = 1; break;              /* PLANES */
    case 88:                            /* LOGPIXELSX */
    case 90: v = 96; break;             /* LOGPIXELSY */
    default: fatal("GetDeviceCaps(%u), called from 0x%08x", ARG(1), RD(ESP));
    }
    RET_STD(2, v);
}

static void g_SetBkMode(void)
{
    GdiObject *dc = gdi_get(ARG(0), G_DC, "SetBkMode");
    if (ARG(1) != 1 && ARG(1) != 2)
        fatal("SetBkMode(%u), called from 0x%08x", ARG(1), RD(ESP));
    uint32_t old = dc->bk_mode;
    dc->bk_mode = ARG(1);
    RET_STD(2, old);
}

static void g_SetTextColor(void)
{
    GdiObject *dc = gdi_get(ARG(0), G_DC, "SetTextColor");
    uint32_t old = dc->text_color;
    dc->text_color = ARG(1) & 0xffffff;
    RET_STD(2, old);
}

static void g_SetTextAlign(void)
{
    GdiObject *dc = gdi_get(ARG(0), G_DC, "SetTextAlign");
    /* TA_UPDATECP (1) moves a current position nobody else uses */
    if (ARG(1) & ~(uint32_t)(2 | 6 | 8 | 24))
        fatal("SetTextAlign(0x%x), called from 0x%08x", ARG(1), RD(ESP));
    uint32_t old = dc->text_align;
    dc->text_align = ARG(1);
    RET_STD(2, old);
}

/* ---- bitmaps ---- */

static void g_CreateCompatibleBitmap(void)
{
    gdi_get(ARG(0), G_DC, "CreateCompatibleBitmap");
    int w = (int)ARG(1), h = (int)ARG(2);
    if (w <= 0 || h <= 0)
        fatal("CreateCompatibleBitmap(%d, %d), called from 0x%08x", w, h, RD(ESP));
    RET_STD(3, new_bitmap(w, h));
}

/* SelectObject(dc, object): returns the object it replaces */
static void g_SelectObject(void)
{
    GdiObject *dc = gdi_get(ARG(0), G_DC, "SelectObject");
    uint32_t h = ARG(1), old;
    switch (gdi_kind(h)) {
    case G_BITMAP:
        if (dc->target != DC_MEMORY)
            fatal("SelectObject of a bitmap into a non-memory DC, called from 0x%08x", RD(ESP));
        old = dc->bitmap;
        dc->bitmap = h;
        break;
    case G_FONT:
        old = dc->font;
        dc->font = h;
        break;
    default:
        fatal("SelectObject of 0x%08x, called from 0x%08x", h, RD(ESP));
    }
    RET_STD(2, old);
}

static void g_DeleteObject(void)
{
    uint32_t h = ARG(0);
    int kind = gdi_kind(h);
    if (kind != G_BITMAP && kind != G_FONT)
        fatal("DeleteObject of 0x%08x, called from 0x%08x", h, RD(ESP));
    if (h == default_bitmap || h == system_font) {
        RET_STD(1, 0);
        return;
    }
    for (uint32_t i = 0; i < MAX_GDI; i++)
        if (gdi[i].kind == G_DC && (gdi[i].bitmap == h || gdi[i].font == h)) {
            /* Windows refuses to delete a selected object */
            RET_STD(1, 0);
            return;
        }
    GdiObject *o = &gdi[(h - GDI_BASE) / 4];
    if (kind == G_BITMAP)
        heap_free(process_heap(), o->bits);
    o->kind = G_FREE;
    RET_STD(1, 1);
}

/* GetPixel(dc, x, y): COLORREF, CLR_INVALID outside */
static void g_GetPixel(void)
{
    Target t = dc_target(gdi_get(ARG(0), G_DC, "GetPixel"), "GetPixel");
    int x = (int)ARG(1), y = (int)ARG(2);
    if (x < 0 || y < 0 || x >= t.w || y >= t.h) {
        RET_STD(3, 0xffffffffu);
        return;
    }
    RET_STD(3, colorref_rgb(get_rgb(&t, x, y)));
}

/* BitBlt(dst, x, y, w, h, src, sx, sy, rop): SRCCOPY, clipped to both */
static void g_BitBlt(void)
{
    Target d = dc_target(gdi_get(ARG(0), G_DC, "BitBlt"), "BitBlt");
    int x = (int)ARG(1), y = (int)ARG(2), w = (int)ARG(3), h = (int)ARG(4);
    int sx = (int)ARG(6), sy = (int)ARG(7);
    if (ARG(8) != 0xcc0020)
        fatal("BitBlt with raster operation 0x%x, called from 0x%08x", ARG(8), RD(ESP));
    Target s = dc_target(gdi_get(ARG(5), G_DC, "BitBlt"), "BitBlt");
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            int dx = x + i, dy = y + j, px = sx + i, py = sy + j;
            if (dx >= 0 && dy >= 0 && dx < d.w && dy < d.h && px >= 0 && py >= 0 && px < s.w && py < s.h)
                put_rgb(&d, dx, dy, get_rgb(&s, px, py));
        }
    RET_STD(9, 1);
}

/* ---- fonts and text ---- */

static stbtt_fontinfo face[2];  /* regular, bold */
static int face_ascent[2], face_descent[2], face_em[2];

static const stbtt_fontinfo *font_face(const GdiObject *f, int *k)
{
    if (!face_em[0]) {
        const unsigned char *data[2] = {font_sans_regular, font_sans_bold};
        for (int i = 0; i < 2; i++) {
            if (!stbtt_InitFont(&face[i], data[i], 0))
                fatal("the built-in font %d does not load", i);
            int gap;
            stbtt_GetFontVMetrics(&face[i], &face_ascent[i], &face_descent[i], &gap);
            face_em[i] = ttUSHORT(face[i].data + face[i].head + 18);   /* unitsPerEm */
        }
    }
    *k = f->weight >= 600;
    return &face[*k];
}

/* CreateFontA(height, width, escapement, orientation, weight, italic,
 * underline, strikeout, charset, out precision, clip precision, quality,
 * pitch and family, face). A negative height is the em size, a positive
 * one the cell height (ascent plus descent), as in GDI. */
static void g_CreateFontA(void)
{
    int32_t height = (int32_t)ARG(0);
    const char *name = ARG(13) ? gstr(ARG(13)) : "";
    if (ARG(1) || ARG(2) || ARG(3) || (ARG(7) & 0xff) || strcasecmp(name, "Arial") || height == 0)
        fatal("CreateFontA(%d, width %u, escapement %u, strikeout %u, \"%s\"), called from 0x%08x", height, ARG(1),
              ARG(2), ARG(7) & 0xff, name, RD(ESP));
    uint32_t h = gdi_new(G_FONT);
    GdiObject *f = gdi_get(h, G_FONT, "CreateFontA");
    f->height = height;
    f->weight = (int)ARG(4) ? (int)ARG(4) : 400;
    f->italic = ARG(5) & 0xff;
    f->underline = ARG(6) & 0xff;
    f->quality = (int)(ARG(11) & 0xff);
    /* GuiEngine2 asks for EASTEUROPE_CHARSET in Polish, Czech and Hungarian
     * and RUSSIAN_CHARSET in Russian; DEFAULT_CHARSET is the system's, 1252 */
    switch (ARG(8) & 0xff) {
    case 0: case 1: f->codepage = CP_1252; break;
    case 238: f->codepage = CP_1250; break;
    case 204: f->codepage = CP_1251; break;
    default: fatal("CreateFontA with charset %u: no code page for it, called from 0x%08x", ARG(8) & 0xff, RD(ESP));
    }
    if (f->italic)
        fatal("CreateFontA of an italic font, called from 0x%08x", RD(ESP));
    int k;
    const stbtt_fontinfo *fi = font_face(f, &k);
    f->scale = height < 0 ? stbtt_ScaleForMappingEmToPixels(fi, (float)-height) : stbtt_ScaleForPixelHeight(fi, (float)height);
    f->ascent = (int)lroundf(face_ascent[k] * f->scale);
    f->descent = (int)lroundf(-face_descent[k] * f->scale);
    LOGV("CreateFontA(%d, weight %d, quality %d) = 0x%08x: ascent %d, descent %d", height, f->weight, f->quality, h,
         f->ascent, f->descent);
    RET_STD(14, h);
}

/* the upper halves of the Windows code pages, as Unicode; the bytes
 * Windows leaves undefined stand for themselves */
static const uint16_t code_pages[CP_COUNT][128] = {
    [CP_1252] = {
        0x20ac, 0x0081, 0x201a, 0x0192, 0x201e, 0x2026, 0x2020, 0x2021, 0x02c6, 0x2030,
        0x0160, 0x2039, 0x0152, 0x008d, 0x017d, 0x008f, 0x0090, 0x2018, 0x2019, 0x201c,
        0x201d, 0x2022, 0x2013, 0x2014, 0x02dc, 0x2122, 0x0161, 0x203a, 0x0153, 0x009d,
        0x017e, 0x0178, 0x00a0, 0x00a1, 0x00a2, 0x00a3, 0x00a4, 0x00a5, 0x00a6, 0x00a7,
        0x00a8, 0x00a9, 0x00aa, 0x00ab, 0x00ac, 0x00ad, 0x00ae, 0x00af, 0x00b0, 0x00b1,
        0x00b2, 0x00b3, 0x00b4, 0x00b5, 0x00b6, 0x00b7, 0x00b8, 0x00b9, 0x00ba, 0x00bb,
        0x00bc, 0x00bd, 0x00be, 0x00bf, 0x00c0, 0x00c1, 0x00c2, 0x00c3, 0x00c4, 0x00c5,
        0x00c6, 0x00c7, 0x00c8, 0x00c9, 0x00ca, 0x00cb, 0x00cc, 0x00cd, 0x00ce, 0x00cf,
        0x00d0, 0x00d1, 0x00d2, 0x00d3, 0x00d4, 0x00d5, 0x00d6, 0x00d7, 0x00d8, 0x00d9,
        0x00da, 0x00db, 0x00dc, 0x00dd, 0x00de, 0x00df, 0x00e0, 0x00e1, 0x00e2, 0x00e3,
        0x00e4, 0x00e5, 0x00e6, 0x00e7, 0x00e8, 0x00e9, 0x00ea, 0x00eb, 0x00ec, 0x00ed,
        0x00ee, 0x00ef, 0x00f0, 0x00f1, 0x00f2, 0x00f3, 0x00f4, 0x00f5, 0x00f6, 0x00f7,
        0x00f8, 0x00f9, 0x00fa, 0x00fb, 0x00fc, 0x00fd, 0x00fe, 0x00ff,
    },
    [CP_1250] = {
        0x20ac, 0x0081, 0x201a, 0x0083, 0x201e, 0x2026, 0x2020, 0x2021, 0x0088, 0x2030,
        0x0160, 0x2039, 0x015a, 0x0164, 0x017d, 0x0179, 0x0090, 0x2018, 0x2019, 0x201c,
        0x201d, 0x2022, 0x2013, 0x2014, 0x0098, 0x2122, 0x0161, 0x203a, 0x015b, 0x0165,
        0x017e, 0x017a, 0x00a0, 0x02c7, 0x02d8, 0x0141, 0x00a4, 0x0104, 0x00a6, 0x00a7,
        0x00a8, 0x00a9, 0x015e, 0x00ab, 0x00ac, 0x00ad, 0x00ae, 0x017b, 0x00b0, 0x00b1,
        0x02db, 0x0142, 0x00b4, 0x00b5, 0x00b6, 0x00b7, 0x00b8, 0x0105, 0x015f, 0x00bb,
        0x013d, 0x02dd, 0x013e, 0x017c, 0x0154, 0x00c1, 0x00c2, 0x0102, 0x00c4, 0x0139,
        0x0106, 0x00c7, 0x010c, 0x00c9, 0x0118, 0x00cb, 0x011a, 0x00cd, 0x00ce, 0x010e,
        0x0110, 0x0143, 0x0147, 0x00d3, 0x00d4, 0x0150, 0x00d6, 0x00d7, 0x0158, 0x016e,
        0x00da, 0x0170, 0x00dc, 0x00dd, 0x0162, 0x00df, 0x0155, 0x00e1, 0x00e2, 0x0103,
        0x00e4, 0x013a, 0x0107, 0x00e7, 0x010d, 0x00e9, 0x0119, 0x00eb, 0x011b, 0x00ed,
        0x00ee, 0x010f, 0x0111, 0x0144, 0x0148, 0x00f3, 0x00f4, 0x0151, 0x00f6, 0x00f7,
        0x0159, 0x016f, 0x00fa, 0x0171, 0x00fc, 0x00fd, 0x0163, 0x02d9,
    },
    [CP_1251] = {
        0x0402, 0x0403, 0x201a, 0x0453, 0x201e, 0x2026, 0x2020, 0x2021, 0x20ac, 0x2030,
        0x0409, 0x2039, 0x040a, 0x040c, 0x040b, 0x040f, 0x0452, 0x2018, 0x2019, 0x201c,
        0x201d, 0x2022, 0x2013, 0x2014, 0x0098, 0x2122, 0x0459, 0x203a, 0x045a, 0x045c,
        0x045b, 0x045f, 0x00a0, 0x040e, 0x045e, 0x0408, 0x00a4, 0x0490, 0x00a6, 0x00a7,
        0x0401, 0x00a9, 0x0404, 0x00ab, 0x00ac, 0x00ad, 0x00ae, 0x0407, 0x00b0, 0x00b1,
        0x0406, 0x0456, 0x0491, 0x00b5, 0x00b6, 0x00b7, 0x0451, 0x2116, 0x0454, 0x00bb,
        0x0458, 0x0405, 0x0455, 0x0457, 0x0410, 0x0411, 0x0412, 0x0413, 0x0414, 0x0415,
        0x0416, 0x0417, 0x0418, 0x0419, 0x041a, 0x041b, 0x041c, 0x041d, 0x041e, 0x041f,
        0x0420, 0x0421, 0x0422, 0x0423, 0x0424, 0x0425, 0x0426, 0x0427, 0x0428, 0x0429,
        0x042a, 0x042b, 0x042c, 0x042d, 0x042e, 0x042f, 0x0430, 0x0431, 0x0432, 0x0433,
        0x0434, 0x0435, 0x0436, 0x0437, 0x0438, 0x0439, 0x043a, 0x043b, 0x043c, 0x043d,
        0x043e, 0x043f, 0x0440, 0x0441, 0x0442, 0x0443, 0x0444, 0x0445, 0x0446, 0x0447,
        0x0448, 0x0449, 0x044a, 0x044b, 0x044c, 0x044d, 0x044e, 0x044f,
    },
};

static int unicode_of(const GdiObject *f, uint8_t c)
{
    return c >= 0x80 ? code_pages[f->codepage][c - 0x80] : c;
}

/* GDI advances by whole pixels per character */
static int char_advance(const GdiObject *f, uint8_t c)
{
    int k, adv, lsb;
    const stbtt_fontinfo *fi = font_face(f, &k);
    stbtt_GetCodepointHMetrics(fi, unicode_of(f, c), &adv, &lsb);
    return (int)lroundf(adv * f->scale);
}

static int text_width(const GdiObject *f, const uint8_t *s, size_t n)
{
    int w = 0;
    for (size_t i = 0; i < n; i++)
        w += char_advance(f, s[i]);
    return w;
}

/* Draws n characters with the top of the cell at (x, y), clipped to clip
 * (x0, y0, x1, y1). Antialiased when the font asks for it
 * (ANTIALIASED_QUALITY), otherwise at a coverage of one half, which is
 * what GDI's unsmoothed text looks like. */
static void draw_text(GdiObject *dc, int x, int y, const uint8_t *s, size_t n, const int clip[4])
{
    Target t = dc_target(dc, "text output");
    GdiObject *f = gdi_get(dc->font, G_FONT, "text output");
    int k;
    const stbtt_fontinfo *fi = font_face(f, &k);
    int cx0 = clip[0] > 0 ? clip[0] : 0, cy0 = clip[1] > 0 ? clip[1] : 0;
    int cx1 = clip[2] < t.w ? clip[2] : t.w, cy1 = clip[3] < t.h ? clip[3] : t.h;
    uint32_t fg = colorref_rgb(dc->text_color);
    int width = text_width(f, s, n), height = f->ascent + f->descent;
    if (dc->bk_mode == 2) {
        uint32_t bg = colorref_rgb(dc->bk_color);
        for (int py = y; py < y + height; py++)
            for (int px = x; px < x + width; px++)
                if (px >= cx0 && py >= cy0 && px < cx1 && py < cy1)
                    put_rgb(&t, px, py, bg);
    }
    bool smooth = f->quality == 4 || f->quality == 5;
    int pen = x, base = y + f->ascent;
    for (size_t i = 0; i < n; i++) {
        int gw, gh, ox, oy;
        unsigned char *g = stbtt_GetCodepointBitmap(fi, f->scale, f->scale, unicode_of(f, s[i]), &gw, &gh, &ox, &oy);
        for (int gy = 0; g && gy < gh; gy++)
            for (int gx = 0; gx < gw; gx++) {
                int a = g[gy * gw + gx], px = pen + ox + gx, py = base + oy + gy;
                if (!a || px < cx0 || py < cy0 || px >= cx1 || py >= cy1)
                    continue;
                if (!smooth) {
                    if (a >= 128)
                        put_rgb(&t, px, py, fg);
                    continue;
                }
                uint32_t bgc = get_rgb(&t, px, py), out = 0;
                for (int sh = 0; sh < 24; sh += 8) {
                    int fc = (int)(fg >> sh & 0xff), bc = (int)(bgc >> sh & 0xff);
                    out |= (uint32_t)((fc * a + bc * (255 - a) + 127) / 255) << sh;
                }
                put_rgb(&t, px, py, out);
            }
        stbtt_FreeBitmap(g, NULL);
        pen += char_advance(f, s[i]);
    }
    if (f->underline)
        for (int px = x; px < x + width; px++)
            if (px >= cx0 && base + 1 >= cy0 && px < cx1 && base + 1 < cy1)
                put_rgb(&t, px, base + 1, fg);
}

/* TextOutA(dc, x, y, string, length) */
static void g_TextOutA(void)
{
    GdiObject *dc = gdi_get(ARG(0), G_DC, "TextOutA");
    GdiObject *f = gdi_get(dc->font, G_FONT, "TextOutA");
    int x = (int)ARG(1), y = (int)ARG(2), n = (int)ARG(4);
    const uint8_t *s = MEM + ARG(3);
    int w = text_width(f, s, (size_t)n);
    if ((dc->text_align & 6) == 6)
        x -= w / 2;
    else if (dc->text_align & 2)
        x -= w;
    if ((dc->text_align & 24) == 24)
        y -= f->ascent;
    else if (dc->text_align & 8)
        y -= f->ascent + f->descent;
    static const int noclip[4] = {-0x40000000, -0x40000000, 0x40000000, 0x40000000};
    draw_text(dc, x, y, s, (size_t)n, noclip);
    RET_STD(5, 1);
}

/* GetTextExtentPoint32A(dc, string, length, SIZE *) */
static void g_GetTextExtentPoint32A(void)
{
    GdiObject *dc = gdi_get(ARG(0), G_DC, "GetTextExtentPoint32A");
    GdiObject *f = gdi_get(dc->font, G_FONT, "GetTextExtentPoint32A");
    WD(ARG(3), (uint32_t)text_width(f, MEM + ARG(1), ARG(2)));
    WD(ARG(3) + 4, (uint32_t)(f->ascent + f->descent));
    RET_STD(4, 1);
}

#define DT_CENTER 0x1
#define DT_RIGHT 0x2
#define DT_VCENTER 0x4
#define DT_BOTTOM 0x8
#define DT_WORDBREAK 0x10
#define DT_SINGLELINE 0x20
#define DT_NOCLIP 0x100
#define DT_CALCRECT 0x400
#define DT_NOPREFIX 0x800

/* DrawTextA(dc, string, length, RECT *, format): returns the text height.
 * Lines break at \n (and \r\n), and with DT_WORDBREAK between words that
 * do not fit; '&' marks the next character as a mnemonic and is dropped
 * unless DT_NOPREFIX. */
static void u_DrawTextA(void)
{
    GdiObject *dc = gdi_get(ARG(0), G_DC, "DrawTextA");
    GdiObject *f = gdi_get(dc->font, G_FONT, "DrawTextA");
    int32_t len = (int32_t)ARG(2);
    uint32_t r = ARG(3), fmt = ARG(4);
    if (fmt & ~(uint32_t)(DT_CENTER | DT_RIGHT | DT_VCENTER | DT_BOTTOM | DT_WORDBREAK | DT_SINGLELINE | DT_NOCLIP |
                          DT_CALCRECT | DT_NOPREFIX))
        fatal("DrawTextA with format 0x%x, called from 0x%08x", fmt, RD(ESP));
    const char *src = gstr(ARG(1));
    size_t n = len < 0 ? strlen(src) : (size_t)len;
    uint8_t *text = malloc(n + 1);
    size_t tn = 0;
    for (size_t i = 0; i < n; i++) {
        if (src[i] == '&' && !(fmt & DT_NOPREFIX)) {
            if (i + 1 < n && src[i + 1] == '&')
                text[tn++] = (uint8_t)src[i++];
            continue;
        }
        text[tn++] = (uint8_t)src[i];
    }
    int left = (int32_t)RD(r), top = (int32_t)RD(r + 4), right = (int32_t)RD(r + 8), bottom = (int32_t)RD(r + 12);
    int line_h = f->ascent + f->descent;

    /* lines as (start, length) */
    size_t starts[256], lens[256], nl = 0;
    size_t i = 0;
    while (i <= tn && nl < 256) {
        size_t e = i;
        while (e < tn && text[e] != '\n')
            e++;
        size_t ln = e - i;
        if (ln && text[i + ln - 1] == '\r')
            ln--;
        if (fmt & DT_SINGLELINE) {
            ln = tn - i;
            e = tn;
        }
        /* word wrap: cut after the last space that still fits */
        while ((fmt & DT_WORDBREAK) && !(fmt & DT_SINGLELINE) && ln && text_width(f, text + i, ln) > right - left &&
               nl < 255) {
            size_t cut = ln;
            while (cut > 0 && text_width(f, text + i, cut) > right - left)
                cut--;
            size_t sp = cut;
            while (sp > 0 && text[i + sp] != ' ')
                sp--;
            if (sp == 0)
                break;          /* one word wider than the box stays whole */
            starts[nl] = i;
            lens[nl++] = sp;
            i += sp + 1;
            ln -= sp + 1;
        }
        starts[nl] = i;
        lens[nl++] = ln;
        if (e >= tn)
            break;
        i = e + 1;
    }
    int total = line_h * (int)nl;
    if (fmt & DT_CALCRECT) {
        int widest = 0;
        for (size_t l = 0; l < nl; l++) {
            int w = text_width(f, text + starts[l], lens[l]);
            widest = w > widest ? w : widest;
        }
        WD(r + 8, (uint32_t)(left + widest));
        WD(r + 12, (uint32_t)(top + total));
        free(text);
        RET_STD(5, (uint32_t)total);
        return;
    }
    int y = top;
    if (fmt & DT_SINGLELINE) {
        if (fmt & DT_VCENTER)
            y = top + (bottom - top - line_h) / 2;
        else if (fmt & DT_BOTTOM)
            y = bottom - line_h;
    }
    int clip[4] = {left, top, right, bottom};
    if (fmt & DT_NOCLIP)
        clip[0] = clip[1] = -0x40000000, clip[2] = clip[3] = 0x40000000;
    for (size_t l = 0; l < nl; l++, y += line_h) {
        int w = text_width(f, text + starts[l], lens[l]);
        int x = fmt & DT_CENTER ? left + (right - left - w) / 2 : fmt & DT_RIGHT ? right - w : left;
        draw_text(dc, x, y, text + starts[l], lens[l], clip);
    }
    free(text);
    RET_STD(5, (uint32_t)total);
}

/* LineDDA(x1, y1, x2, y2, LINEDDAPROC, LPARAM): calls the game's
 * procedure (stdcall: x, y, lparam) for each point of the line, the end
 * point left out as on Windows. The statistics screen draws its graphs
 * with it (0x56b583). Steps along the longer axis, Bresenham style. */
static void g_LineDDA(void)
{
    int x = (int)ARG(0), y = (int)ARG(1);
    int dx = (int)ARG(2) - x, dy = (int)ARG(3) - y;
    uint32_t proc = ARG(4), data = ARG(5);
    int sx = dx < 0 ? -1 : 1, sy = dy < 0 ? -1 : 1;
    dx = abs(dx);
    dy = abs(dy);
    bool flat = dx > dy;
    int n = flat ? dx : dy, minor = flat ? dy : dx;
    int err = 2 * minor - n;
    for (int i = 0; i < n; i++) {
        PUSH32(data);
        PUSH32((uint32_t)y);
        PUSH32((uint32_t)x);
        if (!guest_call(proc))
            return;
        if (err > 0) {
            if (flat)
                y += sy;
            else
                x += sx;
            err -= 2 * n;
        }
        err += 2 * minor;
        if (flat)
            x += sx;
        else
            y += sy;
    }
    RET_STD(6, 1);
}

const NativeExport gdi32_exports[] = {
    {"gdi32", "LineDDA", g_LineDDA},
    {"gdi32", "CreateCompatibleDC", g_CreateCompatibleDC},
    {"gdi32", "DeleteDC", g_DeleteDC},
    {"gdi32", "GetDeviceCaps", g_GetDeviceCaps},
    {"gdi32", "SetBkMode", g_SetBkMode},
    {"gdi32", "SetTextColor", g_SetTextColor},
    {"gdi32", "SetTextAlign", g_SetTextAlign},
    {"gdi32", "CreateCompatibleBitmap", g_CreateCompatibleBitmap},
    {"gdi32", "SelectObject", g_SelectObject},
    {"gdi32", "DeleteObject", g_DeleteObject},
    {"gdi32", "GetPixel", g_GetPixel},
    {"gdi32", "BitBlt", g_BitBlt},
    {"gdi32", "CreateFontA", g_CreateFontA},
    {"gdi32", "TextOutA", g_TextOutA},
    {"gdi32", "GetTextExtentPoint32A", g_GetTextExtentPoint32A},
    {"user32", "GetDC", u_GetDC},
    {"user32", "ReleaseDC", u_ReleaseDC},
    {"user32", "DrawTextA", u_DrawTextA},
    {NULL, NULL, NULL},
};
